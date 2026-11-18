/*
 * docker.c
 *
 * Administration > Docker: dockerd and Docker Compose stacks.
 *
 * rc never waits on Docker. start_docker() only launches one long-lived
 * background process, "dockerctl worker". The worker finds the Docker
 * storage, writes /etc/docker/daemon.json, runs dockerd and starts each stack
 * once the conditions of its stage hold:
 *
 *   Early      dockerd answers (dockerd itself is started from
 *              start_services(), i.e. once the LAN is up)
 *   After WAN  the primary WAN has come up and NTP has synced, or
 *              NTP_GRACE seconds have passed since WAN up without NTP
 *              (registries need a sane clock for TLS on boards with no RTC)
 *   Late       After WAN, plus start_services() has finished, plus
 *              docker_late_delay seconds
 *   Manual     never by itself; only "dockerctl stack up NAME"
 *
 * Early stacks never pull an image (no WAN yet); one that fails is tried
 * again, with pulling allowed, in the After WAN stage.
 *
 * Every "docker compose" call is a child the worker watches without blocking
 * on it (see "jobs"), killed if it runs past docker_up_timeout. Stacks of a
 * stage start in parallel, one per CPU and at most PARALLEL_MAX at once; a
 * stage is queued as soon as its conditions hold and the stage before it has
 * been queued, so one slow stack never holds up the rest, and web page
 * buttons and a USB unmount are acted on at once.
 *
 * The rest of rc only calls docker_signal(), which touches a flag file and
 * pokes the worker with SIGUSR1. Flags live in DS (tmpfs), so a worker
 * started later (service docker restart) sees what has already happened.
 *
 * Docker is told to keep out of networking: no iptables rules, no IP
 * forwarding or masquerade changes, no userland proxy. The Tomato firewall
 * owns all of it.
 *
 * Storage: /opt/docker on the boot disk (outside what sbin/upgrade cleans,
 * so it survives upgrades), or <mountpoint>/tomato-docker on the partition
 * whose filesystem UUID is docker_uuid (ext4, btrfs or xfs). An internal
 * partition (NVMe, SATA, eMMC, SD) is used wherever it is mounted, and
 * mounted on /mnt/docker by the worker if nothing has; a USB partition is
 * waited for until hotplug or the user's Init script mounts it. Every stage
 * waits for the storage. Under the data root: engine/ is dockerd's
 * data-root, stacks/<name>/compose.yaml is one stack.
 *
 * Stack list: nvram docker_stacks = "name<mode<desc>...", mode 0 manual,
 * 1 early, 2 after WAN, 3 late. The name is also the Compose project name and
 * the directory name.
 *
 * Hooks into the rest of rc: start_docker()/stop_docker() in
 * start_services()/stop_services() and the service table ("docker");
 * docker_signal() at the end of start_services() ("services"), in
 * start_wan_done() ("wan") and in mount_partition() ("mount");
 * docker_storage_leaving() in umount_mountpoint(); the dockerctl applet.
 */

#include "rc.h"

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <sys/resource.h>
#include <mntent.h>
#include <signal.h>
#include <dirent.h>
#include <limits.h>
#include <stdarg.h>
#include <fcntl.h>
#include <sys/select.h>
#include <sys/mount.h>

#ifdef TCONFIG_DOCKER

/* needed by logmsg() */
#define LOGMSG_DISABLE		DISABLE_SYSLOG_OS
#define LOGMSG_NVDEBUG		"docker_debug"

#define DOCKER_SOCK		"/var/run/docker.sock"
#define DOCKER_PIDFILE		"/var/run/docker.pid"
#define DOCKER_CONF_DIR		"/etc/docker"
#define DOCKER_CONF		DOCKER_CONF_DIR "/daemon.json"
#define DOCKER_BOOT_ROOT	"/opt/docker"
#define DOCKER_PART_DIR		"tomato-docker"
#define DOCKER_MNT		"/mnt/docker"		/* where rc mounts an internal partition itself */
#define DOCKERD_BIN		"/usr/bin/dockerd"

/* worker state, all in tmpfs; httpd reads DS_STATE, DS_ROOT, DS_STACK and DS_LOG */
#define DS			"/var/lib/dockerctl"
#define DS_PID			DS "/worker.pid"
#define DS_STATE		DS "/state"
#define DS_ROOT			DS "/root"
#define DS_REQ			DS "/req"
#define DS_STACK		DS "/stack"
#define DS_LOG			DS "/log"
#define DS_CLI			DS "/cli"	/* DOCKER_CONFIG for the docker CLI */

#define STACK_NAME_MAX		32
#define STACKS_MAX		64
#define LOG_MAX			(64 * 1024)	/* per-stack log is cleared past this */
#define DAEMON_WAIT		60		/* s before a dockerd that does not answer is logged */
#define DAEMON_RELAUNCH		30		/* s between attempts to start a dockerd that died */
#define NTP_GRACE		30		/* s after WAN up to go on without NTP */
#define STOP_WAIT		30		/* s for all stacks to stop on the way down */
#define WORKER_EXIT_WAIT	60		/* s for the worker to finish stopping everything */
#define PARALLEL_MAX		3		/* stage starts at once, at most (also capped at the CPU count) */
#define TICK_IDLE		5
#define TICK_BUSY		1

enum { MODE_MANUAL = 0, MODE_EARLY, MODE_WAN, MODE_LATE };

static volatile sig_atomic_t poked;
static volatile sig_atomic_t quit;
static volatile sig_atomic_t release;

/* ---------------------------------------------------------------- helpers */

/* [a-z0-9][a-z0-9_-]{0,31}: a Compose project name and a safe file name */
static int valid_name(const char *n)
{
	int i;

	if (!n || !((*n >= 'a' && *n <= 'z') || (*n >= '0' && *n <= '9')))
		return 0;

	for (i = 0; n[i]; i++) {
		if (i >= STACK_NAME_MAX)
			return 0;
		if (!((n[i] >= 'a' && n[i] <= 'z') || (n[i] >= '0' && n[i] <= '9') || n[i] == '_' || n[i] == '-'))
			return 0;
	}

	return 1;
}

static void mkdirs(void)
{
	mkdir(DS, 0755);
	mkdir(DS_REQ, 0700);
	mkdir(DS_STACK, 0755);
	mkdir(DS_LOG, 0755);
	mkdir(DS_CLI, 0700);
}

static void set_state(const char *s)
{
	mkdir(DS, 0755);
	f_write_string(DS_STATE, s, 0, 0644);
}

/* alive and not a zombie (rc's init reaps its children on its own schedule) */
static int proc_alive(pid_t pid)
{
	char path[32], buf[256];
	char *p;

	if (pid <= 0)
		return 0;

	snprintf(path, sizeof(path), "/proc/%d/stat", (int)pid);
	if (f_read_string(path, buf, sizeof(buf)) <= 0)
		return 0;

	/* "pid (comm) S ..." - comm may hold spaces, the state follows the last ')' */
	if ((p = strrchr(buf, ')')) == NULL)
		return 0;

	return (p[1] == ' ') && (p[2] != 'Z') && (p[2] != 'X');
}

static pid_t worker_pid(void)
{
	char buf[16];
	pid_t pid;

	if (f_read_string(DS_PID, buf, sizeof(buf)) <= 0)
		return 0;

	pid = atoi(buf);

	return proc_alive(pid) ? pid : 0;
}

static time_t flag_time(const char *what)
{
	char path[64];
	struct stat st;

	snprintf(path, sizeof(path), DS "/flag-%s", what);

	return (stat(path, &st) == 0) ? st.st_mtime : 0;
}

/* nvram value reduced to the characters of an IPv4 address or CIDR */
static void clean_addr(const char *in, char *out, size_t len, const char *def)
{
	size_t n = 0;

	for (; *in && n + 1 < len; in++) {
		if ((*in >= '0' && *in <= '9') || *in == '.' || *in == '/')
			out[n++] = *in;
	}
	out[n] = 0;

	if (n < 7)
		strlcpy(out, def, len);
}

/* -------------------------------------------------------------- stack list */

struct stack {
	char name[STACK_NAME_MAX + 1];
	int mode;
};

static int read_stacks(struct stack *st, int max)
{
	char *nv, *nvp, *b;
	char *name, *mode, *desc;
	int n = 0;

	if ((nv = nvp = strdup(nvram_safe_get("docker_stacks"))) == NULL)
		return 0;

	while ((b = strsep(&nvp, ">")) != NULL && n < max) {
		if (vstrsep(b, "<", &name, &mode, &desc) < 2)
			continue;
		if (!valid_name(name))
			continue;
		strlcpy(st[n].name, name, sizeof(st[n].name));
		st[n].mode = atoi(mode);
		n++;
	}
	free(nv);

	return n;
}

static int stack_listed(const char *name)
{
	struct stack st[STACKS_MAX];
	int i, n;

	n = read_stacks(st, STACKS_MAX);
	for (i = 0; i < n; i++) {
		if (strcmp(st[i].name, name) == 0)
			return 1;
	}

	return 0;
}

/* per-stack marker files under DS_STACK: NAME.held (user ran "down"), NAME.retry (Early failed),
 * NAME.busy (a job is queued or running, for the web page) */
static int marker(const char *name, const char *kind, int op) /* op: 0 test, 1 set, -1 clear */
{
	char path[128];

	snprintf(path, sizeof(path), DS_STACK "/%s.%s", name, kind);
	if (op > 0)
		return f_write_string(path, "", 0, 0644);
	if (op < 0)
		return unlink(path);

	return f_exists(path);
}

/* NAME.busy holds "ACTION SINCE": "queued" while waiting in the stage queue */
static void busy_mark(const char *name, const char *action)
{
	char path[128], buf[48];

	snprintf(path, sizeof(path), DS_STACK "/%s.busy", name);
	snprintf(buf, sizeof(buf), "%s %ld", action, (long)time(NULL));
	f_write_string(path, buf, 0, 0644);
}

static void clear_markers(void)
{
	DIR *d;
	struct dirent *de;
	char path[300];
	size_t len;

	if ((d = opendir(DS_STACK)) == NULL)
		return;

	while ((de = readdir(d)) != NULL) {
		len = strlen(de->d_name);
		if ((len > 5 && strcmp(de->d_name + len - 5, ".held") == 0) ||
		    (len > 5 && strcmp(de->d_name + len - 5, ".busy") == 0) ||
		    (len > 6 && strcmp(de->d_name + len - 6, ".retry") == 0)) {
			snprintf(path, sizeof(path), DS_STACK "/%s", de->d_name);
			unlink(path);
		}
	}
	closedir(d);
}

/* ----------------------------------------------------------------- storage */

/* device node for a filesystem UUID: udev's by-uuid link, else findfs */
static int uuid_device(const char *uuid, char *dev, size_t len)
{
	char path[128], cmd[96], buf[PATH_MAX];
	FILE *fp;
	const char *p;

	for (p = uuid; *p; p++) {
		if (!((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f') || (*p >= 'A' && *p <= 'F') || *p == '-'))
			return 0;
	}
	if ((p - uuid) < 4 || (p - uuid) > 36)
		return 0;

	snprintf(path, sizeof(path), "/dev/disk/by-uuid/%s", uuid);
	if (realpath(path, buf) != NULL) {
		strlcpy(dev, buf, len);
		return 1;
	}

	snprintf(cmd, sizeof(cmd), "findfs UUID=%s 2>/dev/null", uuid);
	if ((fp = popen(cmd, "r")) == NULL)
		return 0;
	buf[0] = 0;
	if (fgets(buf, sizeof(buf), fp) == NULL)
		buf[0] = 0;
	pclose(fp);
	buf[strcspn(buf, "\r\n")] = 0;

	if (buf[0] != '/')
		return 0;
	strlcpy(dev, buf, len);

	return 1;
}

/* overlay2 needs one of these under the data root */
static int fs_ok(const char *type)
{
	return (strcmp(type, "ext4") == 0) || (strcmp(type, "btrfs") == 0) || (strcmp(type, "xfs") == 0);
}

/* is block device DEV (/dev/sdb1, /dev/nvme0n1p2, ...) on a USB bus */
static int dev_is_usb(const char *dev)
{
	char path[128], real[PATH_MAX];
	const char *base = strrchr(dev, '/');

	snprintf(path, sizeof(path), "/sys/class/block/%s", base ? base + 1 : dev);
	if (realpath(path, real) == NULL)
		return 1; /* unknown: do not mount it ourselves */

	return strstr(real, "/usb") != NULL;
}

/* the filesystem type blkid sees on DEV */
static int dev_fstype(const char *dev, char *type, size_t len)
{
	char cmd[PATH_MAX + 48];
	FILE *fp;

	snprintf(cmd, sizeof(cmd), "blkid -s TYPE -o value '%s' 2>/dev/null", dev);
	if ((fp = popen(cmd, "r")) == NULL)
		return 0;
	if (fgets(type, len, fp) == NULL)
		type[0] = 0;
	pclose(fp);
	type[strcspn(type, "\r\n")] = 0;

	return type[0] != 0;
}

static int we_mounted;		/* DOCKER_MNT is ours to unmount */
static time_t mount_tried;
static int warned_fs;

/*
 * An internal partition (NVMe, SATA, eMMC, SD) that nothing has mounted:
 * hotplug only mounts sd* devices, and only with USB automount on, so rc
 * mounts it itself. USB drives are left to hotplug or the user's Init script.
 */
static void mount_internal(const char *dev)
{
	char type[16];
	time_t now = time(NULL);

	if (now - mount_tried < DAEMON_RELAUNCH && mount_tried)
		return;
	mount_tried = now;

	if (dev_is_usb(dev))
		return;

	if (!dev_fstype(dev, type, sizeof(type)) || !fs_ok(type)) {
		if (!warned_fs++)
			logmsg(LOG_WARNING, "docker: %s is %s, not ext4, btrfs or xfs; not using it", dev, type[0] ? type : "unformatted");
		return;
	}

	mkdir(DOCKER_MNT, 0755);
	if (mount(dev, DOCKER_MNT, type, MS_NOATIME, NULL) != 0) {
		logmsg(LOG_ERR, "docker: cannot mount %s on %s: %s", dev, DOCKER_MNT, strerror(errno));
		return;
	}

	we_mounted = 1;
	logmsg(LOG_INFO, "docker: mounted %s on %s", dev, DOCKER_MNT);
}

static void umount_internal(void)
{
	if (!we_mounted)
		return;

	if (umount(DOCKER_MNT) != 0) {
		logmsg(LOG_WARNING, "docker: %s is busy, detaching it", DOCKER_MNT);
		umount2(DOCKER_MNT, MNT_DETACH);
	}
	we_mounted = 0;
}

/*
 * The Docker data root, created if need be. 0 while it is not available
 * (partition not there or not mounted yet, mounted read-only, or not a
 * filesystem overlay2 can use).
 */
/* ROOT = the Docker folder on DEV, if DEV is mounted read-write with a filesystem Docker can use */
static int mounted_root(const char *dev, char *root, size_t len)
{
	FILE *fp;
	struct mntent *m;
	int found = 0;

	if ((fp = setmntent("/proc/mounts", "r")) == NULL)
		return 0;

	while ((m = getmntent(fp)) != NULL) {
		if (strcmp(m->mnt_fsname, dev) != 0)
			continue;
		if (hasmntopt(m, "ro"))
			continue;
		if (!fs_ok(m->mnt_type)) {
			if (!warned_fs++)
				logmsg(LOG_WARNING, "docker: %s is %s, not ext4, btrfs or xfs; not using it", dev, m->mnt_type);
			continue;
		}
		snprintf(root, len, "%s/%s", m->mnt_dir, DOCKER_PART_DIR);
		found = 1;
		break;
	}
	endmntent(fp);

	return found;
}

static int resolve_root(char *root, size_t len)
{
	/* the partition found last time: while it stays mounted, no UUID lookup (findfs scans every disk) */
	static char root_dev[PATH_MAX];
	char dev[PATH_MAX];

	if (nvram_get_int("docker_storage") == 0) {
		strlcpy(root, DOCKER_BOOT_ROOT, len);
		if ((mkdir(root, 0711) != 0) && (errno != EEXIST))
			return 0;
		return 1;
	}

	if (!root_dev[0] || !mounted_root(root_dev, root, len)) {
		root_dev[0] = 0;
		if (!uuid_device(nvram_safe_get("docker_uuid"), dev, sizeof(dev)))
			return 0;

		/* look for it among the mounts; if absent and internal, mount it and look again */
		if (!mounted_root(dev, root, len)) {
			mount_internal(dev);
			if (!mounted_root(dev, root, len))
				return 0;
		}
		strlcpy(root_dev, dev, sizeof(root_dev));
	}

	if ((mkdir(root, 0711) != 0) && (errno != EEXIST))
		return 0;

	return 1;
}

/* ------------------------------------------------------------------ dockerd */

static int write_daemon_json(const char *root)
{
	char pool[24], bip[24], lan[24], dns[48];
	char *buf;
	int ret;

	clean_addr(nvram_safe_get("docker_pool"), pool, sizeof(pool), "172.31.0.0/16");
	clean_addr(nvram_safe_get("docker_bip"), bip, sizeof(bip), "172.30.0.1/24");
	clean_addr(nvram_safe_get("lan_ipaddr"), lan, sizeof(lan), "");
	if (lan[0])
		snprintf(dns, sizeof(dns), ",\n  \"dns\": [ \"%s\" ]", lan);
	else
		dns[0] = 0;

	if (asprintf(&buf,
	             "{\n"
	             "  \"data-root\": \"%s/engine\",\n"
	             "  \"iptables\": false,\n"
	             "  \"ip6tables\": false,\n"
	             "  \"ip-forward\": false,\n"
	             "  \"ip-masq\": false,\n"
	             "  \"userland-proxy\": false,\n"
	             "  \"bip\": \"%s\",\n"
	             "  \"default-address-pools\": [ { \"base\": \"%s\", \"size\": 24 } ]%s,\n"
	             "  \"log-level\": \"warn\",\n"
	             "  \"log-driver\": \"json-file\",\n"
	             "  \"log-opts\": { \"max-size\": \"10m\", \"max-file\": \"3\" },\n"
	             "  \"shutdown-timeout\": 10\n"
	             "}\n",
	             root, bip, pool, dns) < 0)
		return 0;

	mkdir(DOCKER_CONF_DIR, 0755);
	ret = (f_write_string(DOCKER_CONF, buf, 0, 0644) > 0);
	free(buf);

	return ret;
}

static int dockerd_alive(void)
{
	return pidof("dockerd") > 0;
}

/* GET /_ping over the socket: 1 once dockerd answers 200 */
static int docker_ping(void)
{
	static const char req[] = "GET /_ping HTTP/1.0\r\nHost: docker\r\n\r\n";
	struct sockaddr_un sa;
	struct timeval tv = { 2, 0 };
	char buf[64];
	int fd, n, len = 0, ok = 0;

	if ((fd = socket(AF_UNIX, SOCK_STREAM, 0)) < 0)
		return 0;

	setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
	setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

	memset(&sa, 0, sizeof(sa));
	sa.sun_family = AF_UNIX;
	strlcpy(sa.sun_path, DOCKER_SOCK, sizeof(sa.sun_path));

	if ((connect(fd, (struct sockaddr *)&sa, sizeof(sa)) == 0) &&
	    (send(fd, req, sizeof(req) - 1, MSG_NOSIGNAL) == (ssize_t)(sizeof(req) - 1))) {
		while (len < (int)sizeof(buf) - 1) {
			if ((n = recv(fd, buf + len, sizeof(buf) - 1 - len, 0)) <= 0)
				break;
			len += n;
		}
		buf[len] = 0;
		ok = (strncmp(buf, "HTTP/1.", 7) == 0) && (strncmp(buf + 9, "200", 3) == 0);
	}
	close(fd);

	return ok;
}

/*
 * dockerd starts at nice 10 so it does not compete with the rest of boot.
 * Once it answers, it and containerd go back to normal priority, so that
 * containers (forked later from containerd) run at normal priority too.
 * setpriority() on Linux is per thread, hence the walk over /proc/PID/task.
 */
static void renice_threads(pid_t pid)
{
	char path[32];
	DIR *d;
	struct dirent *de;
	int tid;

	if (pid <= 0)
		return;

	snprintf(path, sizeof(path), "/proc/%d/task", (int)pid);
	if ((d = opendir(path)) == NULL)
		return;

	while ((de = readdir(d)) != NULL) {
		if ((tid = atoi(de->d_name)) > 0)
			setpriority(PRIO_PROCESS, tid, 0);
	}
	closedir(d);
}

/*
 * dockerd only logs to stdout/stderr; pipe that to syslog. (Buildroot's
 * dockerd-syslog-wrapper.sh does the same, but is only installed along with
 * its S60dockerd init script, which a BR2_INIT_RC image does not get.)
 */
static void launch_dockerd(int quiet)
{
	char *argv[] = { "sh", "-c",
	                 "exec nice -n 10 " DOCKERD_BIN " --config-file " DOCKER_CONF " --pidfile " DOCKER_PIDFILE
	                 " 2>&1 | logger -t dockerd", NULL };
	pid_t pid;

	if (_eval(argv, NULL, 0, &pid) != 0)
		logmsg(LOG_ERR, "docker: failed to start dockerd");
	else if (!quiet)
		logmsg(LOG_INFO, "docker: starting dockerd");
}

/* ------------------------------------------------------------ compose calls */

static void stack_log(const char *name, const char *fmt, ...)
{
	char path[128];
	struct stat st;
	FILE *fp;
	va_list ap;
	time_t now = time(NULL);
	char ts[32];

	snprintf(path, sizeof(path), DS_LOG "/%s.log", name);
	if ((stat(path, &st) == 0) && (st.st_size > LOG_MAX))
		truncate(path, 0);

	if ((fp = fopen(path, "a")) == NULL)
		return;

	strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", localtime(&now));
	fprintf(fp, "=== %s ", ts);
	va_start(ap, fmt);
	vfprintf(fp, fmt, ap);
	va_end(ap);
	fputc('\n', fp);
	fclose(fp);
}

static int compose_file(const char *root, const char *name, char *file, size_t len)
{
	static const char *names[] = { "compose.yaml", "compose.yml", "docker-compose.yaml", "docker-compose.yml", NULL };
	int i;

	for (i = 0; names[i]; i++) {
		snprintf(file, len, "%s/stacks/%s/%s", root, name, names[i]);
		if (f_exists(file))
			return 1;
	}

	return 0;
}

/*
 * Start "docker compose ACTION" for one stack, output appended to its log.
 * Returns the child's pid, or -1. The child leads its own process group
 * (_eval does setsid), so a timeout can take down everything under it.
 */
static pid_t compose_spawn(const char *root, const char *name, const char *action, const char *pull)
{
	char dir[PATH_MAX], file[PATH_MAX], log[128];
	char *argv[20];
	int n = 0, have_file;
	pid_t pid;

	snprintf(dir, sizeof(dir), "%s/stacks/%s", root, name);
	have_file = compose_file(root, name, file, sizeof(file));

	/* everything but tearing down needs the file */
	if (!have_file && strcmp(action, "down") != 0 && strcmp(action, "stop") != 0) {
		stack_log(name, "%s: no compose.yaml in %s", action, dir);
		logmsg(LOG_WARNING, "docker: stack %s: no compose.yaml in %s", name, dir);
		return -1;
	}

	argv[n++] = "docker";
	argv[n++] = "compose";
	argv[n++] = "--project-name";
	argv[n++] = (char *)name;
	if (have_file) {
		argv[n++] = "--project-directory";
		argv[n++] = dir;
		argv[n++] = "-f";
		argv[n++] = file;
	}

	/* update: up with --pull always, so newer images are fetched and only the containers whose image changed are recreated */
	if (strcmp(action, "up") == 0 || strcmp(action, "update") == 0) {
		argv[n++] = "up";
		argv[n++] = "-d";
		argv[n++] = "--remove-orphans";
		argv[n++] = "--pull";
		argv[n++] = (char *)pull;
	}
	else if (strcmp(action, "down") == 0) {
		argv[n++] = "down";
		argv[n++] = "--remove-orphans";
	}
	else if (strcmp(action, "stop") == 0) {
		argv[n++] = "stop";
		argv[n++] = "-t";
		argv[n++] = "10";
	}
	else if (strcmp(action, "restart") == 0) {
		argv[n++] = "restart";
	}
	else if (strcmp(action, "pull") == 0) {
		argv[n++] = "pull";
	}
	else
		return -1;
	argv[n] = NULL;

	stack_log(name, "%s%s%s", action, (pull ? " --pull " : ""), (pull ? pull : ""));
	snprintf(log, sizeof(log), ">>" DS_LOG "/%s.log", name);

	if (_eval(argv, log, 0, &pid) != 0)
		return -1;

	return pid;
}

/* Wait for one compose child until deadline; kill its group past it. Exit code, or -1 on timeout. */
static int compose_wait(pid_t pid, time_t deadline)
{
	int st, i;
	pid_t w;

	for (;;) {
		w = waitpid(pid, &st, WNOHANG);
		if (w == pid)
			return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + (WIFSIGNALED(st) ? WTERMSIG(st) : 0);
		if (w < 0 && errno != EINTR)
			return (errno == ECHILD) ? 0 : -1;
		if (time(NULL) >= deadline)
			break;
		usleep(200 * 1000);
	}

	kill(-pid, SIGTERM);
	for (i = 0; i < 25; i++) {
		if (waitpid(pid, &st, WNOHANG) == pid)
			return -1;
		usleep(200 * 1000);
	}
	kill(-pid, SIGKILL);
	waitpid(pid, &st, 0);

	return -1;
}

/* record and log how a compose call ended: RC -1 timed out, -2 no compose file, -3 exit code lost */
static void result(const char *name, const char *action, int rc)
{
	char buf[64], path[128];

	if (rc == -1) {
		stack_log(name, "%s: gave up after %d s", action, nvram_get_int("docker_up_timeout"));
		logmsg(LOG_WARNING, "docker: stack %s: %s did not finish in %d s, stopped it", name, action, nvram_get_int("docker_up_timeout"));
	}
	else if (rc == -3)
		stack_log(name, "%s: ended (exit code not known)", action);
	else if (rc != 0)
		logmsg(LOG_WARNING, "docker: stack %s: %s failed (%d), see its log", name, action, rc);
	else
		logmsg(LOG_INFO, "docker: stack %s: %s done", name, action);

	/* "ACTION RC TIME" for the web page */
	snprintf(buf, sizeof(buf), "%s %d %ld", action, rc, (long)time(NULL));
	snprintf(path, sizeof(path), DS_STACK "/%s.result", name);
	f_write_string(path, buf, 0, 0644);
}

/* ------------------------------------------------------------------- jobs */

/*
 * Each compose call is a job: a child the worker watches but never blocks
 * on. Stage starts go through a FIFO queue and at most max_parallel of them
 * run at once; a stage's stacks are queued once the stage's conditions hold,
 * so stages start in order, but a slow stack holds up only itself. Button
 * presses from the web page skip the queue. One job per stack at a time.
 */

struct job {
	pid_t pid;
	char name[STACK_NAME_MAX + 1];
	char action[12];
	int early;		/* an Early "up": on failure, try again once the WAN is up */
	int queued;		/* from the stage queue (counts against max_parallel) */
	time_t deadline;
	time_t kill_at;		/* SIGTERM sent; SIGKILL at this time */
};

struct pending {
	char name[STACK_NAME_MAX + 1];
	char pull[8];
	int early;
};

static struct job jobs[STACKS_MAX];
static struct pending queue[STACKS_MAX * 2];
static int nqueue;
static int max_parallel;

/*
 * Container firewall rules (rc/docker_fw.c) follow containers starting and
 * stopping: a "docker events" child reports each start/die on a pipe, and
 * every finished job counts too. Refills are debounced by FW_DEBOUNCE.
 */
#define FW_DEBOUNCE	1
#define FW_RETRY	5
#define EVENTS_RETRY	10	/* a watcher that keeps exiting is started again at most this often */

static pid_t events_pid;
static int events_fd = -1;
static time_t events_next;	/* not before this time: the next start of the watcher */
static int events_warned;
static int fw_dirty;
static time_t fw_due;

static void fw_mark(int delay)
{
	time_t t = time(NULL) + delay;

	if (!fw_dirty || t < fw_due)
		fw_due = t;
	fw_dirty = 1;
}

static void stop_events(void)
{
	if (events_pid > 0) {
		kill(events_pid, SIGTERM);
		waitpid(events_pid, NULL, 0);
	}
	events_pid = 0;
	if (events_fd >= 0)
		close(events_fd);
	events_fd = -1;
}

static void start_events(void)
{
	char *argv[] = { "docker", "events", "--filter", "type=container",
	                 "--filter", "event=start", "--filter", "event=die",
	                 "--format", "{{.Actor.ID}}", NULL };	/* Docker 29 has no .ID on events */
	int fd[2], devnull;
	pid_t pid;

	if (pipe(fd) < 0)
		return;

	if ((pid = fork()) < 0) {
		close(fd[0]);
		close(fd[1]);
		return;
	}

	if (pid == 0) {
		setsid();
		signal(SIGTERM, SIG_DFL);
		signal(SIGCHLD, SIG_DFL);
		signal(SIGPIPE, SIG_DFL);
		if ((devnull = open("/dev/null", O_RDWR)) >= 0) {
			dup2(devnull, STDIN_FILENO);
			dup2(devnull, STDERR_FILENO);
		}
		dup2(fd[1], STDOUT_FILENO);
		close(fd[0]);
		close(fd[1]);
		execvp(argv[0], argv);
		_exit(127);
	}

	close(fd[1]);
	fcntl(fd[0], F_SETFL, fcntl(fd[0], F_GETFL) | O_NONBLOCK);
	fcntl(fd[0], F_SETFD, FD_CLOEXEC);
	events_fd = fd[0];
	events_pid = pid;
}

/* drain the events pipe: anything there means containers changed */
static void read_events(void)
{
	char buf[512];
	ssize_t n;

	if (events_fd < 0)
		return;

	while ((n = read(events_fd, buf, sizeof(buf))) > 0)
		fw_mark(FW_DEBOUNCE);

	if (n == 0) { /* the child went away; started again on the next pass */
		close(events_fd);
		events_fd = -1;
	}
}

static int busy(const char *name)
{
	int i;

	for (i = 0; i < STACKS_MAX; i++) {
		if (jobs[i].pid > 0 && strcmp(jobs[i].name, name) == 0)
			return 1;
	}

	return 0;
}

static int queued(const char *name)
{
	int i;

	for (i = 0; i < nqueue; i++) {
		if (strcmp(queue[i].name, name) == 0)
			return 1;
	}

	return 0;
}

static int running(int only_queued)
{
	int i, n = 0;

	for (i = 0; i < STACKS_MAX; i++) {
		if (jobs[i].pid > 0 && (!only_queued || jobs[i].queued))
			n++;
	}

	return n;
}

static int job_start(const char *root, const char *name, const char *action, const char *pull, int early, int from_queue)
{
	pid_t pid;
	int i;

	for (i = 0; i < STACKS_MAX && jobs[i].pid > 0; i++)
		;
	if (i >= STACKS_MAX)
		return 0;

	if ((pid = compose_spawn(root, name, action, pull)) < 0) {
		marker(name, "busy", -1);
		result(name, action, -2);
		return 1; /* nothing to wait for; the result is already recorded */
	}
	busy_mark(name, action);

	jobs[i].pid = pid;
	strlcpy(jobs[i].name, name, sizeof(jobs[i].name));
	strlcpy(jobs[i].action, action, sizeof(jobs[i].action));
	jobs[i].early = early;
	jobs[i].queued = from_queue;
	jobs[i].deadline = time(NULL) + nvram_get_int("docker_up_timeout");
	jobs[i].kill_at = 0;

	return 1;
}

static void enqueue(const char *name, const char *pull, int early)
{
	if (nqueue >= (int)(sizeof(queue) / sizeof(queue[0])) || queued(name) || marker(name, "held", 0))
		return;

	strlcpy(queue[nqueue].name, name, sizeof(queue[nqueue].name));
	strlcpy(queue[nqueue].pull, pull, sizeof(queue[nqueue].pull));
	queue[nqueue].early = early;
	nqueue++;
	busy_mark(name, "queued");
}

/* start queued stacks while there is room; a stack with a job running waits its turn */
static void run_queue(const char *root)
{
	int i, j;

	for (i = 0; i < nqueue && running(1) < max_parallel; ) {
		if (busy(queue[i].name)) {
			i++;
			continue;
		}
		if (!job_start(root, queue[i].name, "up", queue[i].pull, queue[i].early, 1))
			marker(queue[i].name, "busy", -1);
		for (j = i; j < nqueue - 1; j++)
			queue[j] = queue[j + 1];
		nqueue--;
	}
}

static void enqueue_stage(int mode)
{
	struct stack st[STACKS_MAX];
	int i, n;

	n = read_stacks(st, STACKS_MAX);
	for (i = 0; i < n; i++) {
		if (mode == MODE_EARLY) {
			/* no WAN yet: an image that is not there is fetched in the After WAN stage */
			if (st[i].mode == MODE_EARLY)
				enqueue(st[i].name, "never", 1);
		}
		else if (mode == MODE_WAN) {
			if (st[i].mode == MODE_WAN || marker(st[i].name, "retry", 0)) {
				marker(st[i].name, "retry", -1);
				if (!busy(st[i].name))
					enqueue(st[i].name, "missing", 0);
			}
		}
		else if (st[i].mode == mode)
			enqueue(st[i].name, "missing", 0);
	}
}

/* job I is over: record it, free its slot. RC -3: it ended, but someone else reaped it */
static void job_done(int i, int rc, int wan_started)
{
	if (jobs[i].kill_at)
		rc = -1;
	marker(jobs[i].name, "busy", -1);
	result(jobs[i].name, jobs[i].action, rc);

	if (jobs[i].early && rc != 0) {
		if (wan_started)
			enqueue(jobs[i].name, "missing", 0);	/* the WAN stage has gone by: retry now */
		else
			marker(jobs[i].name, "retry", 1);
	}
	jobs[i].pid = 0;
	fw_mark(FW_DEBOUNCE);
}

/* reap finished jobs, enforce time limits */
static void check_jobs(int wan_started)
{
	time_t now = time(NULL);
	pid_t w;
	int st, i;

	while ((w = waitpid(-1, &st, WNOHANG)) > 0) {
		for (i = 0; i < STACKS_MAX && jobs[i].pid != w; i++)
			;
		if (i >= STACKS_MAX) {
			if (w == events_pid)
				events_pid = 0;
			continue; /* not a job: the dockerd wrapper, the events child */
		}
		job_done(i, WIFEXITED(st) ? WEXITSTATUS(st) : 128 + (WIFSIGNALED(st) ? WTERMSIG(st) : 0), wan_started);
	}

	for (i = 0; i < STACKS_MAX; i++) {
		if (jobs[i].pid <= 0)
			continue;
		/*
		 * Reaped behind our back (a synchronous _eval()'s chld_reap() takes every
		 * zombie): it is over, the exit code is lost. Never signal its pid again,
		 * which may belong to something else by now.
		 */
		if (waitpid(jobs[i].pid, &st, WNOHANG) < 0 && errno == ECHILD) {
			logmsg(LOG_WARNING, "docker: stack %s: lost track of its %s; it has ended", jobs[i].name, jobs[i].action);
			job_done(i, -3, wan_started);
			continue;
		}
		if (!jobs[i].kill_at && now >= jobs[i].deadline) {
			kill(-jobs[i].pid, SIGTERM);
			jobs[i].kill_at = now + 5;
		}
		else if (jobs[i].kill_at && now >= jobs[i].kill_at)
			kill(-jobs[i].pid, SIGKILL);
	}
}

/* stop every job now (going down, or letting go of the storage) */
static void cancel_jobs(void)
{
	int i, n;

	for (i = 0; i < nqueue; i++)
		marker(queue[i].name, "busy", -1);
	nqueue = 0;
	for (i = 0; i < STACKS_MAX; i++) {
		if (jobs[i].pid > 0)
			kill(-jobs[i].pid, SIGTERM);
	}

	for (n = 0; n < 50 && running(0); n++) {
		usleep(100 * 1000);
		check_jobs(0);
	}

	for (i = 0; i < STACKS_MAX; i++) {
		if (jobs[i].pid > 0) {
			kill(-jobs[i].pid, SIGKILL);
			waitpid(jobs[i].pid, NULL, 0);
			marker(jobs[i].name, "busy", -1);
			jobs[i].pid = 0;
		}
	}
}

/* "dockerctl stack ACTION NAME" requests, queued as DS_REQ/NAME holding ACTION */
static void run_requests(const char *root)
{
	DIR *d;
	struct dirent *de;
	char path[300], act[16];

	if ((d = opendir(DS_REQ)) == NULL)
		return;

	while ((de = readdir(d)) != NULL) {
		if (!valid_name(de->d_name))
			continue;
		if (busy(de->d_name))
			continue; /* left for when its current job is done */

		snprintf(path, sizeof(path), DS_REQ "/%s", de->d_name);
		if (f_read_string(path, act, sizeof(act)) <= 0)
			act[0] = 0;
		unlink(path);
		act[strcspn(act, "\r\n")] = 0;

		if (!stack_listed(de->d_name))
			continue;

		if (strcmp(act, "down") == 0) {
			marker(de->d_name, "held", 1); /* stays down until the user brings it up */
			job_start(root, de->d_name, "down", NULL, 0, 0);
		}
		else if (strcmp(act, "up") == 0) {
			marker(de->d_name, "held", -1);
			job_start(root, de->d_name, "up", "missing", 0, 0);
		}
		else if (strcmp(act, "restart") == 0) {
			marker(de->d_name, "held", -1);
			job_start(root, de->d_name, "restart", NULL, 0, 0);
		}
		else if (strcmp(act, "pull") == 0)
			job_start(root, de->d_name, "pull", NULL, 0, 0);
		else if (strcmp(act, "update") == 0) {
			marker(de->d_name, "held", -1);
			job_start(root, de->d_name, "update", "always", 0, 0);
		}
	}
	closedir(d);
}

/*
 * On the way down: stop every listed stack (in parallel, STOP_WAIT in all)
 * so that "restart: unless-stopped" containers stay stopped until their stage
 * comes round again, then dockerd itself.
 */
static void shutdown_all(const char *root)
{
	struct stack st[STACKS_MAX];
	pid_t pid[STACKS_MAX];
	time_t deadline;
	int i, n;

	cancel_jobs();
	stop_events();

	if (dockerd_alive() && docker_ping()) {
		n = read_stacks(st, STACKS_MAX);
		for (i = 0; i < n; i++)
			pid[i] = compose_spawn(root, st[i].name, "stop", NULL);

		deadline = time(NULL) + STOP_WAIT;
		for (i = 0; i < n; i++) {
			if (pid[i] > 0)
				compose_wait(pid[i], deadline);
		}
	}

	if (dockerd_alive()) {
		logmsg(LOG_INFO, "docker: stopping dockerd");
		killall_tk_period_wait("dockerd", 150);
	}

	fw_dirty = 0;
	docker_fw_clear();
}

/* ------------------------------------------------------------------ worker */

static void on_signal(int sig)
{
	/*
	 * SIGUSR1 (a request) makes the loop go round again at once. SIGCHLD only
	 * cuts a sleep short (select() returns): setting poked for it would skip
	 * the next sleep after any child, and a pass that starts one would spin.
	 */
	if (sig == SIGCHLD)
		return;
	if (sig == SIGUSR1)
		poked = 1;
	else if (sig == SIGUSR2)
		release = 1;
	else
		quit = 1;	/* SIGTERM, SIGINT */
}

static int worker(void)
{
	struct sigaction sa;
	char root[PATH_MAX], released[PATH_MAX] = "";
	char buf[16];
	time_t now, launched = 0, wan_t, wan_done_t = 0, svc_t;
	int up = 0, early = 0, wan = 0, late = 0, warned = 0, tick;
	long ncpu;

	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = on_signal;
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = SA_NOCLDSTOP;
	sigaction(SIGUSR1, &sa, NULL);
	sigaction(SIGUSR2, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGCHLD, &sa, NULL);	/* a finished job wakes the loop; reaping is done there */
	signal(SIGHUP, SIG_IGN);
	signal(SIGPIPE, SIG_IGN);

	/* stage starts in parallel: one per CPU, at most PARALLEL_MAX */
	ncpu = sysconf(_SC_NPROCESSORS_ONLN);
	max_parallel = (ncpu < 1) ? 1 : (ncpu > PARALLEL_MAX ? PARALLEL_MAX : (int)ncpu);

	mkdirs();
	snprintf(buf, sizeof(buf), "%d", (int)getpid());
	f_write_string(DS_PID, buf, 0, 0644);
	clear_markers();
	setenv("DOCKER_CONFIG", DS_CLI, 1);
	set_state("storage");

	logmsg(LOG_INFO, "docker: worker started");

	while (!quit) {
		poked = 0;
		now = time(NULL);

		check_jobs(wan);

		/* the partition is about to be unmounted: let go of it */
		if (release) {
			if (up || dockerd_alive())
				shutdown_all(root);
			strlcpy(released, root, sizeof(released));
			up = early = wan = late = 0;
			release = 0;
			set_state("storage");
			continue;
		}

		tick = running(0) ? TICK_BUSY : TICK_IDLE;

		if (!resolve_root(root, sizeof(root))) {
			released[0] = 0;
			if (up) {
				/* storage went away under a running dockerd */
				logmsg(LOG_WARNING, "docker: storage is gone, stopping");
				shutdown_all(root);
				up = early = wan = late = 0;
			}
			set_state("storage");
			goto sleep;
		}

		/* still the partition we let go of: wait for it to be unmounted */
		if (released[0] && strcmp(root, released) == 0)
			goto sleep;
		released[0] = 0;

		if (!up) {
			if (!dockerd_alive() && (now - launched >= DAEMON_RELAUNCH || !launched)) {
				if (!write_daemon_json(root)) {
					logmsg(LOG_ERR, "docker: cannot write %s", DOCKER_CONF);
					set_state("error");
					goto sleep;
				}
				/* say it once, not every DAEMON_RELAUNCH while dockerd keeps dying */
				launch_dockerd(launched != 0 && warned);
				launched = now;
			}

			if (!docker_ping()) {
				set_state("starting");
				if (!warned && launched && (now - launched > DAEMON_WAIT || (now - launched >= 5 && !dockerd_alive()))) {
					logmsg(LOG_WARNING, "docker: dockerd %s; see its own messages (dockerd:) in the log",
					       dockerd_alive() ? "is not answering" : "exited");
					warned = 1;
				}
				tick = TICK_BUSY;
				goto sleep;
			}

			up = 1;
			warned = 0;
			renice_threads(pidof("dockerd"));
			renice_threads(pidof("containerd"));
			f_write_string(DS_ROOT, root, 0, 0644);
			set_state("running");
			logmsg(LOG_INFO, "docker: dockerd is up, data in %s", root);
			fw_mark(0);
		}
		else if (!dockerd_alive()) {
			logmsg(LOG_WARNING, "docker: dockerd exited, starting it again");
			cancel_jobs();
			stop_events();
			docker_fw_clear();
			set_state("starting");
			up = early = wan = late = 0;
			continue;
		}

		/* follow containers for the firewall */
		if ((events_pid <= 0 || events_fd < 0) && now >= events_next) {
			/* it ended within EVENTS_RETRY of its start: say so once (it is retried, and the rules refreshed, every EVENTS_RETRY s) */
			if (events_next && now < events_next + EVENTS_RETRY && !events_warned) {
				logmsg(LOG_WARNING, "docker: \"docker events\" keeps exiting; container firewall rules are refreshed every %d s instead", EVENTS_RETRY);
				events_warned = 1;
			}
			stop_events();
			start_events();
			events_next = now + EVENTS_RETRY;
			fw_mark(FW_DEBOUNCE); /* anything missed while there was no watcher */
		}
		read_events();
		if (fw_dirty && now >= fw_due) {
			fw_dirty = 0;
			if (!docker_fw_apply(1))
				fw_mark(FW_RETRY);
		}

		run_requests(root);

		/* stages are queued in order; each queues once the one before has been queued */
		if (!early) {
			enqueue_stage(MODE_EARLY);
			early = 1;
		}

		if ((wan_t = flag_time("wan")) != 0) {
			if (!wan) {
				if (nvram_get_int("ntp_ready") || (now - wan_t >= NTP_GRACE)) {
					enqueue_stage(MODE_WAN);
					wan = 1;
					wan_done_t = wan_t;
				}
			}
			else if (wan_t > wan_done_t) {
				/* WAN came back: start whatever of this stage is not running (held ones stay down) */
				enqueue_stage(MODE_WAN);
				wan_done_t = wan_t;
			}
		}

		svc_t = flag_time("services");
		if (wan && !late && svc_t && (now - svc_t >= nvram_get_int("docker_late_delay"))) {
			enqueue_stage(MODE_LATE);
			late = 1;
		}

		run_queue(root);
		if (running(0) || nqueue || fw_dirty)
			tick = TICK_BUSY;
sleep:
		if (!poked && !quit && !release) {
			/* cut short by any signal (a finished job included) or a Docker event */
			fd_set rfds;
			struct timeval tv = { tick, 0 };

			FD_ZERO(&rfds);
			if (events_fd >= 0)
				FD_SET(events_fd, &rfds);
			select((events_fd >= 0) ? events_fd + 1 : 0, &rfds, NULL, NULL, &tv);
		}
	}

	if (up || dockerd_alive())
		shutdown_all(root);
	else
		cancel_jobs();
	stop_events();
	umount_internal();

	unlink(DS_PID);
	unlink(DS_ROOT);
	set_state("stopped");
	logmsg(LOG_INFO, "docker: worker stopped");

	return 0;
}

/* -------------------------------------------------------------- public API */

void start_docker(void)
{
	if (!nvram_get_int("docker_enable")) {
		stop_docker();
		return;
	}

	if (worker_pid() > 0)
		return;

	mkdirs();
	xstart("dockerctl", "worker");
}

void stop_docker(void)
{
	pid_t pid;
	int i;

	if ((pid = worker_pid()) > 0) {
		kill(pid, SIGTERM);
		for (i = 0; i < WORKER_EXIT_WAIT * 10 && proc_alive(pid); i++)
			usleep(100 * 1000);
		if (proc_alive(pid)) {
			logmsg(LOG_WARNING, "docker: worker did not stop in %d s, killing it", WORKER_EXIT_WAIT);
			kill(pid, SIGKILL);
		}
	}

	/* no worker, or it gave up */
	if (dockerd_alive())
		killall_tk_period_wait("dockerd", 150);

	unlink(DS_PID);
	if (d_exists(DS))
		set_state("stopped");
}

/* Boot hooks: record that WHAT has happened and wake the worker. Cheap when Docker is off. */
void docker_signal(const char *what)
{
	char path[64];
	pid_t pid;

	/*
	 * Recorded even with Docker off (a tmpfs file, nothing more): Docker
	 * turned on later from the web page must still see that the WAN came up
	 * and that boot finished, or its After WAN and Late stacks never start.
	 */
	mkdir(DS, 0755);
	if (strcmp(what, "mount") != 0) {
		snprintf(path, sizeof(path), DS "/flag-%s", what);
		f_write_string(path, "", 0, 0644);
	}

	if ((pid = worker_pid()) > 0)
		kill(pid, SIGUSR1);
}

/*
 * MNT_DIR is about to be unmounted. If Docker's data is on it, stop the
 * stacks and dockerd first (the worker does it, and then waits for the
 * partition to come back), so the unmount does not fail on a busy device.
 */
void docker_storage_leaving(const char *mnt_dir)
{
	char root[PATH_MAX];
	size_t len = strlen(mnt_dir);
	pid_t pid;
	int i;

	if (nvram_get_int("docker_storage") == 0)
		return;

	if (f_read_string(DS_ROOT, root, sizeof(root)) <= 0)
		return;

	if ((strncmp(root, mnt_dir, len) != 0) || (root[len] != '/'))
		return;

	logmsg(LOG_INFO, "docker: %s is being unmounted, stopping Docker on it", mnt_dir);

	if ((pid = worker_pid()) > 0) {
		kill(pid, SIGUSR2);
		/* give the worker a moment to pick it up, then wait for dockerd to be gone */
		usleep(500 * 1000);
		for (i = 0; i < WORKER_EXIT_WAIT * 10 && dockerd_alive(); i++)
			usleep(100 * 1000);
	}
	else if (dockerd_alive())
		killall_tk_period_wait("dockerd", 150);
}

/*
 * dockerctl worker                  the background worker (started by start_docker)
 * dockerctl signal WHAT             same as docker_signal()
 * dockerctl stack ACTION NAME       queue up|down|restart|pull|update for a listed stack
 * dockerctl status                  print the worker state
 */
int dockerctl_main(int argc, char *argv[])
{
	char path[128], buf[32];
	pid_t pid;

	if (argc >= 2 && strcmp(argv[1], "worker") == 0) {
		if (worker_pid() > 0) {
			fprintf(stderr, "dockerctl: worker already running\n");
			return 1;
		}
		return worker();
	}

	if (argc == 3 && strcmp(argv[1], "signal") == 0) {
		if (strcmp(argv[2], "wan") && strcmp(argv[2], "services") && strcmp(argv[2], "mount")) {
			fprintf(stderr, "dockerctl: unknown signal %s\n", argv[2]);
			return 1;
		}
		docker_signal(argv[2]);
		return 0;
	}

	if (argc == 4 && strcmp(argv[1], "stack") == 0) {
		if (strcmp(argv[2], "up") && strcmp(argv[2], "down") && strcmp(argv[2], "restart") && strcmp(argv[2], "pull") && strcmp(argv[2], "update")) {
			fprintf(stderr, "dockerctl: unknown action %s\n", argv[2]);
			return 1;
		}
		/* distinct exit codes: httpd tells the user which one it was */
		if (!valid_name(argv[3]) || !stack_listed(argv[3])) {
			fprintf(stderr, "dockerctl: no stack named %s\n", argv[3]);
			return 2;
		}
		if ((pid = worker_pid()) <= 0) {
			fprintf(stderr, "dockerctl: Docker is not running\n");
			return 3;
		}
		mkdirs();
		snprintf(path, sizeof(path), DS_REQ "/%s", argv[3]);
		f_write_string(path, argv[2], 0, 0600);
		kill(pid, SIGUSR1);
		return 0;
	}

	if (argc == 2 && strcmp(argv[1], "status") == 0) {
		if (f_read_string(DS_STATE, buf, sizeof(buf)) <= 0)
			strlcpy(buf, "stopped", sizeof(buf));
		printf("%s\n", buf);
		return 0;
	}

	fprintf(stderr, "usage: dockerctl worker | signal wan|services|mount | stack up|down|restart|pull|update NAME | status\n");

	return 1;
}

#endif /* TCONFIG_DOCKER */
