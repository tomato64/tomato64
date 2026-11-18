/*
 * docker_api.c
 *
 * Administration > Docker: the page's data and actions, behind the normal
 * web UI login.
 *
 * The Docker socket is root-equivalent, so the browser never reaches it: only
 * the calls named below are passed on, with every argument checked. Every
 * change is a POST carrying the page's _http_id, checked like any other form.
 * Stack actions go through rc ("dockerctl stack ...", queued for the Docker
 * worker in rc/docker.c) so they get the same time limits as at boot.
 *
 *   GET  docker/state               worker state, data root, last result per stack
 *   GET  docker/ps                  GET /containers/json?all=1
 *   GET  docker/info                GET /info
 *   GET  docker/images              GET /images/json
 *   GET  docker/stats               memory and CPU time per running container (cgroup files)
 *   GET  docker/log?name=NAME&from=N   a stack's compose log from byte N ("SIZE RESET" line first)
 *   GET  docker/clog?id=ID&since=T  a container's log, all or after T, Docker's stream frames removed
 *   GET  docker/compose?name=NAME   a stack's compose file
 *   GET  docker/parts               partitions Docker storage could go on
 *   GET  docker/plans               per saved stack, the services and ports its compose file makes
 *   POST docker/compose             name, content, check=1 to only check it
 *   POST docker/stack               action=up|down|restart|pull|update, name; action=purge: delete
 *                                   its named volumes and its folder (the page then unlists it)
 *   POST docker/ctl                 action=start|stop|restart|remove, id
 *   POST docker/prune               id: remove that image (the page picks the unused ones)
 *
 * Hooks into the rest of httpd: three rows in mime_handlers[] and the include
 * that declares them.
 */

#include "tomato.h"
#include "docker_api.h"
#include "api.h"	/* mime_json */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <dirent.h>
#include <signal.h>
#include <limits.h>
#include <time.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <mntent.h>

/* needed by logmsg() */
#define LOGMSG_DISABLE		DISABLE_SYSLOG_OSM
#define LOGMSG_NVDEBUG		"docker_debug"

#define DOCKER_SOCK		"/var/run/docker.sock"
#define DOCKER_PREFIX		"docker/"
#define DOCKER_BOOT_ROOT	"/opt/docker"		/* must match rc/docker.c */
#define DOCKER_PART_DIR		"tomato-docker"		/* must match rc/docker.c */
#define CGROUP_DOCKER		"/sys/fs/cgroup/docker"	/* dockerd's cgroupfs parent */

/* must match rc/docker.c */
#define DS			"/var/lib/dockerctl"
#define DS_STATE		DS "/state"
#define DS_ROOT			DS "/root"
#define DS_STACK		DS "/stack"
#define DS_LOG			DS "/log"
#define DS_CLI			DS "/cli"

#define IO_TIMEOUT_S		15
#define HDR_MAX			4096
#define NAME_MAX_LEN		32
#define COMPOSE_MAX		(64 * 1024)	/* compose file size */
#define COMPOSE_POST_MAX	(256 * 1024)	/* the form, URL-encoded */
#define CHECK_WAIT		15		/* s for "docker compose config" */
#define PURGE_WAIT		60		/* s for each step of deleting a stack's data */

extern char *post_buf;

/* same rule as rc/docker.c: [a-z0-9][a-z0-9_-]{0,31} */
static int valid_name(const char *n)
{
	int i;

	if (!n || !((*n >= 'a' && *n <= 'z') || (*n >= '0' && *n <= '9')))
		return 0;

	for (i = 0; n[i]; i++) {
		if (i >= NAME_MAX_LEN)
			return 0;
		if (!((n[i] >= 'a' && n[i] <= 'z') || (n[i] >= '0' && n[i] <= '9') || n[i] == '_' || n[i] == '-'))
			return 0;
	}

	return 1;
}

/* a container ID: 12 to 64 lower-case hex digits */
static int valid_id(const char *id)
{
	size_t n = strlen(id);

	return (n >= 12) && (n <= 64) && (strspn(id, "0123456789abcdef") == n);
}

static void fail(int status, const char *msg)
{
	send_header(status, NULL, mime_plain, 0);
	web_puts(msg);
}

/* value of KEY in the query string, into OUT */
static int query_get(const char *key, char *out, size_t len)
{
	const char *q = getenv("QUERY_STRING");
	size_t klen = strlen(key);
	size_t n;

	while (q && *q) {
		if ((strncmp(q, key, klen) == 0) && (q[klen] == '=')) {
			q += klen + 1;
			n = strcspn(q, "&");
			if (n >= len)
				return 0;
			memcpy(out, q, n);
			out[n] = 0;
			return 1;
		}
		if ((q = strchr(q, '&')) != NULL)
			q++;
	}

	return 0;
}

static void json_str(const char *s)
{
	for (; *s; s++) {
		if (*s == '"' || *s == '\\')
			web_printf("\\%c", *s);
		else if ((unsigned char)*s < 0x20)
			web_printf("\\u%04x", (unsigned char)*s);
		else
			web_write(s, 1);
	}
}

static void reply_ok(void)
{
	send_header(200, NULL, mime_json, 0);
	web_puts("{\"ok\":true}");
}

/* {"ok":false,"error":"..."} with a 200, so the page can show the text */
static void reply_error(const char *msg)
{
	send_header(200, NULL, mime_json, 0);
	web_puts("{\"ok\":false,\"error\":\"");
	json_str(msg);
	web_puts("\"}");
}

/* where block device DEV is mounted read-write, into MNT */
static int dev_mountpoint(const char *dev, char *mnt, size_t len)
{
	FILE *fp;
	struct mntent *m;
	int found = 0;

	if ((fp = setmntent("/proc/mounts", "r")) == NULL)
		return 0;
	while ((m = getmntent(fp)) != NULL) {
		if (strcmp(m->mnt_fsname, dev) == 0 && !hasmntopt(m, "ro")) {
			strlcpy(mnt, m->mnt_dir, len);
			found = 1;
			break;
		}
	}
	endmntent(fp);

	return found;
}

/* the Docker data root, also when dockerd is not running (for the compose editor) */
static int data_root(char *root, size_t len)
{
	char path[128], dev[PATH_MAX], mnt[PATH_MAX];
	const char *uuid, *p;

	if (f_read_string(DS_ROOT, root, len) > 0) {
		root[strcspn(root, "\r\n")] = 0;
		if (root[0] == '/')
			return 1;
	}

	if (nvram_get_int("docker_storage") == 0) {
		strlcpy(root, DOCKER_BOOT_ROOT, len);
		return 1;
	}

	/* the partition, if it is mounted: same lookup as rc/docker.c */
	uuid = nvram_safe_get("docker_uuid");
	for (p = uuid; *p; p++) {
		if (!((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f') || (*p >= 'A' && *p <= 'F') || *p == '-'))
			return 0;
	}
	if (!*uuid)
		return 0;
	snprintf(path, sizeof(path), "/dev/disk/by-uuid/%s", uuid);
	if (realpath(path, dev) == NULL || !dev_mountpoint(dev, mnt, sizeof(mnt)))
		return 0;
	snprintf(root, len, "%s/%s", mnt, DOCKER_PART_DIR);

	return d_exists(root);
}

static int compose_path(const char *root, const char *name, char *file, size_t len)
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

/* ------------------------------------------------------------ the socket */

static int docker_connect(void)
{
	struct sockaddr_un sa;
	struct timeval tv = { IO_TIMEOUT_S, 0 };
	int fd;

	if ((fd = socket(AF_UNIX, SOCK_STREAM, 0)) < 0)
		return -1;

	setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
	setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

	memset(&sa, 0, sizeof(sa));
	sa.sun_family = AF_UNIX;
	strlcpy(sa.sun_path, DOCKER_SOCK, sizeof(sa.sun_path));

	if (connect(fd, (struct sockaddr *)&sa, sizeof(sa)) < 0) {
		close(fd);
		return -1;
	}

	return fd;
}

/*
 * Send METHOD PATH to dockerd and read its reply header into HDR (HDR_MAX+1).
 * Returns the socket, *status, and the body bytes already read (*body, *n);
 * -1 if dockerd is not there or did not answer sensibly.
 */
static int docker_call(const char *method, const char *path, char *hdr, int *status, char **body, int *n)
{
	char req[512];
	int fd, len, r;

	if ((fd = docker_connect()) < 0)
		return -1;

	/* HTTP/1.0: dockerd answers unchunked and closes when done */
	len = snprintf(req, sizeof(req), "%s %s HTTP/1.0\r\nHost: docker\r\nContent-Length: 0\r\n\r\n", method, path);
	if ((len >= (int)sizeof(req)) || (send(fd, req, len, MSG_NOSIGNAL) != len)) {
		close(fd);
		return -1;
	}

	len = 0;
	*body = NULL;
	while (len < HDR_MAX) {
		if ((r = recv(fd, hdr + len, HDR_MAX - len, 0)) < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (r == 0)
			break;
		len += r;
		hdr[len] = 0;
		if ((*body = strstr(hdr, "\r\n\r\n")) != NULL)
			break;
	}

	if ((*body == NULL) || (sscanf(hdr, "HTTP/%*d.%*d %d", status) != 1)) {
		close(fd);
		return -1;
	}

	*body += 4;
	*n = len - (*body - hdr);

	return fd;
}

/* GET PATH from dockerd and stream its JSON reply to the browser */
static void proxy_get(const char *path)
{
	char hdr[HDR_MAX + 1];
	char *body;
	int fd, n, status;

	if ((fd = docker_call("GET", path, hdr, &status, &body, &n)) < 0) {
		fail(503, "Docker is not running\n");
		return;
	}

	send_header(status, NULL, mime_json, 0);
	if (n > 0)
		web_write(body, n);

	while ((n = recv(fd, hdr, HDR_MAX, 0)) != 0) {
		if (n < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (web_write(hdr, n) != n)
			break;
	}

	close(fd);
}

/* METHOD PATH for an action; dockerd's message on failure */
static void proxy_action(const char *method, const char *path)
{
	char hdr[HDR_MAX + 1];
	char msg[512];
	char *body, *p, *e;
	int fd, n, len, status;

	if ((fd = docker_call(method, path, hdr, &status, &body, &n)) < 0) {
		reply_error("Docker is not running");
		return;
	}

	/* the body of an error is {"message":"..."}; keep the message */
	len = (n < (int)sizeof(msg) - 1) ? n : (int)sizeof(msg) - 1;
	memcpy(msg, body, len);
	while (len < (int)sizeof(msg) - 1 && (n = recv(fd, msg + len, sizeof(msg) - 1 - len, 0)) > 0)
		len += n;
	msg[len] = 0;
	close(fd);

	if (status >= 200 && status < 400) { /* 204 done, 304 already so */
		reply_ok();
		return;
	}

	if ((p = strstr(msg, "\"message\":\"")) != NULL) {
		p += 11;
		if ((e = strchr(p, '"')) != NULL)
			*e = 0;
		reply_error(p);
	}
	else {
		snprintf(msg, sizeof(msg), "Docker answered %d", status);
		reply_error(msg);
	}
}

/* ------------------------------------------------------------ GET routes */

/* {"state":"running","root":"/opt/docker","stacks":{"name":"up 0 1731900000",...}} */
/* "NAME": "contents" for each NAME.SUFFIX in DS_STACK, as members of a JSON object */
static void stack_files(const char *suffix)
{
	char buf[512];
	char path[300];
	DIR *d;
	struct dirent *de;
	size_t len, slen = strlen(suffix);
	int first = 1;

	if ((d = opendir(DS_STACK)) == NULL)
		return;

	while ((de = readdir(d)) != NULL) {
		len = strlen(de->d_name);
		if ((len <= slen) || (strcmp(de->d_name + len - slen, suffix) != 0))
			continue;
		snprintf(path, sizeof(path), DS_STACK "/%s", de->d_name);
		if (f_read_string(path, buf, sizeof(buf)) < 0)
			continue;
		buf[strcspn(buf, "\r\n")] = 0;
		de->d_name[len - slen] = 0;
		if (!valid_name(de->d_name))
			continue;
		web_printf("%s\"%s\":\"", (first ? "" : ","), de->d_name);
		json_str(buf);
		web_puts("\"");
		first = 0;
	}
	closedir(d);
}

/* The mount that holds DOCKER_BOOT_ROOT: the root filesystem (the boot disk)
 * unless something, such as an fstab line or a script, has mounted another
 * filesystem on /opt or on a directory above /opt/docker. The longest mount
 * point that is a path prefix wins; of mounts stacked on one point, the last. */
static void opt_mount(char *mnt, size_t mlen, char *dev, size_t dlen)
{
	FILE *fp;
	struct mntent *m;
	size_t n, best = 0;

	mnt[0] = dev[0] = 0;
	if ((fp = setmntent("/proc/mounts", "r")) == NULL)
		return;
	while ((m = getmntent(fp)) != NULL) {
		if (strcmp(m->mnt_dir, "/") == 0)
			n = 0;
		else {
			n = strlen(m->mnt_dir);
			if (strncmp(DOCKER_BOOT_ROOT, m->mnt_dir, n) != 0 ||
			    (DOCKER_BOOT_ROOT[n] != '/' && DOCKER_BOOT_ROOT[n] != 0))
				continue;
		}
		if (n >= best) {
			best = n;
			strlcpy(mnt, m->mnt_dir, mlen);
			strlcpy(dev, m->mnt_fsname, dlen);
		}
	}
	endmntent(fp);
}

/* worker state, data root, where /opt/docker is, and per stack: last result
 * ("ACTION RC TIME"), a job queued or running ("ACTION SINCE"), held down by
 * the user */
static void get_state(void)
{
	char buf[512], mnt[PATH_MAX], dev[PATH_MAX];

	send_header(200, NULL, mime_json, 0);

	if (f_read_string(DS_STATE, buf, sizeof(buf)) <= 0)
		strlcpy(buf, "stopped", sizeof(buf));
	buf[strcspn(buf, "\r\n")] = 0;
	web_puts("{\"state\":\"");
	json_str(buf);

	if (f_read_string(DS_ROOT, buf, sizeof(buf)) <= 0)
		buf[0] = 0;
	buf[strcspn(buf, "\r\n")] = 0;
	web_puts("\",\"root\":\"");
	json_str(buf);
	opt_mount(mnt, sizeof(mnt), dev, sizeof(dev));
	web_puts("\",\"opt\":{\"mnt\":\"");
	json_str(mnt);
	web_puts("\",\"dev\":\"");
	json_str(dev);
	web_puts("\"}");
	/* the router's clock, for "in progress, 0:41" whatever the browser's clock says */
	web_printf(",\"now\":%ld,\"stacks\":{", (long)time(NULL));
	stack_files(".result");
	web_puts("},\"busy\":{");
	stack_files(".busy");
	web_puts("},\"held\":{");
	stack_files(".held");
	web_puts("}}");
}

/*
 * A stack's compose log (the worker keeps it under LOG_MAX, 64 KB). FROM: the
 * byte offset the page already has, so it is sent only what is new. Reply:
 * "SIZE RESET\n" then the data; RESET 1 means the file is sent from its start
 * (no FROM, or the worker cleared the file since), and the page starts over.
 */
static void get_log(void)
{
	char name[NAME_MAX_LEN + 1], path[128], buf[1024], from[24];
	struct stat st;
	FILE *fp;
	size_t n;
	long start = -1, size = 0;

	if (!query_get("name", name, sizeof(name)) || !valid_name(name)) {
		fail(400, "bad name\n");
		return;
	}
	if (query_get("from", from, sizeof(from)) && from[0] && strspn(from, "0123456789") == strlen(from))
		start = atol(from);

	send_header(200, NULL, mime_plain, 0);

	snprintf(path, sizeof(path), DS_LOG "/%s.log", name);
	if ((fp = fopen(path, "r")) == NULL) {
		web_puts("0 1\n");
		return;
	}
	if (fstat(fileno(fp), &st) == 0)
		size = (long)st.st_size;

	if (start < 0 || start > size) {
		web_printf("%ld 1\n", size);
		start = 0;
	}
	else
		web_printf("%ld 0\n", size);

	fseek(fp, start, SEEK_SET);
	while (start < size && (n = fread(buf, 1, ((size - start) < (long)sizeof(buf)) ? (size_t)(size - start) : sizeof(buf), fp)) > 0) {
		web_write(buf, n);
		start += n;
	}

	fclose(fp);
}

/*
 * A container's log. Without a TTY, Docker sends stdout and stderr as frames:
 * 1 byte stream (0, 1, 2), 3 zero bytes, a 4-byte big-endian length, then the
 * data. With a TTY it sends the raw text. The first 8 bytes tell which.
 */
static void get_clog(void)
{
	char id[72], since[32], path[200];
	char hdr[HDR_MAX + 1];
	unsigned char fh[8];
	char *body;
	int fd, n, status, framed = -1, fhn = 0, i;
	unsigned int left = 0;

	if (!query_get("id", id, sizeof(id)) || !valid_id(id)) {
		fail(400, "bad id\n");
		return;
	}
	/* all of it; with SINCE (unix seconds, fraction allowed) only what came after, for the page to append */
	if (query_get("since", since, sizeof(since)) && since[0] && strspn(since, "0123456789.") == strlen(since))
		snprintf(path, sizeof(path), "/containers/%s/logs?stdout=1&stderr=1&timestamps=1&since=%s", id, since);
	else
		snprintf(path, sizeof(path), "/containers/%s/logs?stdout=1&stderr=1&timestamps=1&tail=all", id);
	if ((fd = docker_call("GET", path, hdr, &status, &body, &n)) < 0) {
		fail(503, "Docker is not running\n");
		return;
	}
	if (status != 200) {
		close(fd);
		fail(status, "no such container\n");
		return;
	}

	send_header(200, NULL, mime_plain, 0);

	for (;;) {
		for (i = 0; i < n; ) {
			if (framed < 0) {
				/* decide on the first 8 bytes (or fewer, if that is all there is) */
				if (n - i >= 8 || fhn + (n - i) >= 8) {
					unsigned char *b = (unsigned char *)body + i;
					framed = (b[0] <= 2) && (b[1] == 0) && (b[2] == 0) && (b[3] == 0);
				}
				else
					framed = 0;
			}
			if (!framed) {
				web_write(body + i, n - i);
				i = n;
				continue;
			}
			if (left == 0) {
				/* collect a frame header, which may straddle two reads */
				fh[fhn++] = body[i++];
				if (fhn == 8) {
					left = ((unsigned)fh[4] << 24) | ((unsigned)fh[5] << 16) | ((unsigned)fh[6] << 8) | fh[7];
					fhn = 0;
				}
				continue;
			}
			{
				int take = ((unsigned)(n - i) < left) ? (n - i) : (int)left;
				web_write(body + i, take);
				i += take;
				left -= take;
			}
		}

		body = hdr;
		if ((n = recv(fd, hdr, HDR_MAX, 0)) == 0)
			break;
		if (n < 0) {
			if (errno == EINTR) {
				n = 0;
				continue;
			}
			break;
		}
	}

	close(fd);
}

/*
 * {"<id>":[memory bytes, CPU microseconds], ...} for every container with a
 * cgroup; the page turns two CPU readings into a percentage. Cheaper than
 * Docker's stats call, which takes a second or more per container.
 */
static void get_stats(void)
{
	char path[PATH_MAX], buf[256];
	DIR *d;
	struct dirent *de;
	unsigned long long mem, usec;
	char *p;
	int first = 1;

	send_header(200, NULL, mime_json, 0);
	web_puts("{");

	if ((d = opendir(CGROUP_DOCKER)) != NULL) {
		while ((de = readdir(d)) != NULL) {
			if (!valid_id(de->d_name) || strlen(de->d_name) != 64)
				continue;

			snprintf(path, sizeof(path), CGROUP_DOCKER "/%s/memory.current", de->d_name);
			mem = (f_read_string(path, buf, sizeof(buf)) > 0) ? strtoull(buf, NULL, 10) : 0;

			usec = 0;
			snprintf(path, sizeof(path), CGROUP_DOCKER "/%s/cpu.stat", de->d_name);
			if (f_read_string(path, buf, sizeof(buf)) > 0 && (p = strstr(buf, "usage_usec ")) != NULL)
				usec = strtoull(p + 11, NULL, 10);

			web_printf("%s\"%s\":[%llu,%llu]", (first ? "" : ","), de->d_name, mem, usec);
			first = 0;
		}
		closedir(d);
	}

	web_puts("}");
}

/*
 * [{"dev":"/dev/nvme0n1p1","label":"data","uuid":"...","type":"ext4",
 *   "size":bytes,"usb":0,"mnt":"/mnt/data"}, ...]
 * Every partition blkid knows that has a filesystem UUID, except the root
 * filesystem, /boot and /nvram, loop, zram and flash devices; the page
 * offers only the ext4, btrfs and xfs ones.
 */
static void get_parts(void)
{
	char line[1024], dev[128], label[128], uuid[64], type[16], path[256], real[PATH_MAX], mnt[PATH_MAX], buf[32];
	struct stat root_st, st;
	const char *base, *p, *q;
	unsigned long long sectors;
	FILE *fp;
	char *k, *v;
	int first = 1;

	send_header(200, NULL, mime_json, 0);
	web_puts("[");

	if (stat("/", &root_st) != 0)
		root_st.st_dev = 0;

	if ((fp = popen("/sbin/blkid 2>/dev/null", "r")) != NULL) {
		while (fgets(line, sizeof(line), fp)) {
			/* /dev/sda1: LABEL="x" UUID="..." TYPE="ext4" ... */
			if ((p = strchr(line, ':')) == NULL || (size_t)(p - line) >= sizeof(dev))
				continue;
			memcpy(dev, line, p - line);
			dev[p - line] = 0;
			label[0] = uuid[0] = type[0] = 0;

			for (q = p + 1; (q = strchr(q, '=')) != NULL; ) {
				/* key: back from '=' to the space before it */
				for (k = (char *)q; k > p && k[-1] != ' '; k--)
					;
				if (q[1] != '"')
					break;
				v = (char *)q + 2;
				if ((q = strchr(v, '"')) == NULL)
					break;
				if (strncmp(k, "LABEL=", 6) == 0)
					snprintf(label, sizeof(label), "%.*s", (int)(q - v), v);
				else if (strncmp(k, "UUID=", 5) == 0)
					snprintf(uuid, sizeof(uuid), "%.*s", (int)(q - v), v);
				else if (strncmp(k, "TYPE=", 5) == 0)
					snprintf(type, sizeof(type), "%.*s", (int)(q - v), v);
				q++;
			}

			base = strrchr(dev, '/');
			base = base ? base + 1 : dev;
			if (!uuid[0] || !type[0] || strcmp(type, "swap") == 0)
				continue;
			if (!strncmp(base, "loop", 4) || !strncmp(base, "zram", 4) || !strncmp(base, "ram", 3) ||
			    !strncmp(base, "mtdblock", 8) || !strncmp(base, "ubi", 3))
				continue;
			if (stat(dev, &st) == 0 && root_st.st_dev && st.st_rdev == root_st.st_dev)
				continue; /* the root filesystem: that is the "boot disk" choice */

			mnt[0] = 0;
			dev_mountpoint(dev, mnt, sizeof(mnt));
			if (!strcmp(mnt, "/") || !strncmp(mnt, "/boot", 5) || !strcmp(mnt, "/nvram"))
				continue;

			snprintf(path, sizeof(path), "/sys/class/block/%s/size", base);
			sectors = (f_read_string(path, buf, sizeof(buf)) > 0) ? strtoull(buf, NULL, 10) : 0;
			snprintf(path, sizeof(path), "/sys/class/block/%s", base);

			web_printf("%s{\"dev\":\"", (first ? "" : ","));
			json_str(dev);
			web_puts("\",\"label\":\"");
			json_str(label);
			web_puts("\",\"uuid\":\"");
			json_str(uuid);
			web_puts("\",\"type\":\"");
			json_str(type);
			web_printf("\",\"size\":%llu,\"usb\":%d,\"mnt\":\"", sectors * 512ULL,
			           (realpath(path, real) != NULL && strstr(real, "/usb") != NULL) ? 1 : 0);
			json_str(mnt);
			web_puts("\"}");
			first = 0;
		}
		pclose(fp);
	}

	web_puts("]");
}

static void get_compose(void)
{
	char name[NAME_MAX_LEN + 1], root[PATH_MAX], file[PATH_MAX], buf[1024];
	FILE *fp;
	size_t n;

	if (!query_get("name", name, sizeof(name)) || !valid_name(name)) {
		fail(400, "bad name\n");
		return;
	}
	if (!data_root(root, sizeof(root))) {
		fail(503, "Docker storage is not available yet\n");
		return;
	}

	send_header(200, NULL, mime_plain, 0);
	if (!compose_path(root, name, file, sizeof(file)) || (fp = fopen(file, "r")) == NULL)
		return; /* empty: a new stack */

	while ((n = fread(buf, 1, sizeof(buf), fp)) > 0)
		web_write(buf, n);
	fclose(fp);
}

/* ----------------------------------------------------------- POST routes */

/*
 * Run ARGV (WHAT, in messages) with stdout and stderr into OUT (">path"), for
 * at most SECS. On failure, what it printed into ERR. OUT is removed unless
 * KEEP and it worked.
 */
static int run_timed(char **argv, const char *what, const char *out, int secs, int keep, char *err, size_t len)
{
	time_t deadline = time(NULL) + secs;
	void (*chld)(int);
	pid_t pid, w;
	int st, ok = 0;
	FILE *fp;
	size_t n = 0;

	/* httpd ignores SIGCHLD (children reaped by the kernel, waitpid() gets
	 * ECHILD); this child's exit status is the whole point, so wait for it */
	chld = signal(SIGCHLD, SIG_DFL);
	if (_eval(argv, out, 0, &pid) != 0) {
		signal(SIGCHLD, chld);
		snprintf(err, len, "could not run %s", what);
		return 0;
	}

	for (;;) {
		w = waitpid(pid, &st, WNOHANG);
		if (w == pid) {
			ok = WIFEXITED(st) && WEXITSTATUS(st) == 0;
			break;
		}
		if ((w < 0 && errno != EINTR) || time(NULL) >= deadline) {
			kill(-pid, SIGKILL);
			waitpid(pid, &st, 0);
			signal(SIGCHLD, chld);
			snprintf(err, len, (w < 0 && errno != EINTR) ? "lost track of %s" : "%s did not answer", what);
			unlink(out + 1);
			return 0;
		}
		usleep(100 * 1000);
	}
	signal(SIGCHLD, chld);

	err[0] = 0;
	if (!ok && (fp = fopen(out + 1, "r")) != NULL) {
		n = fread(err, 1, len - 1, fp);
		err[n] = 0;
		fclose(fp);
		if (!err[0])
			strlcpy(err, "the file is not valid", len);
	}
	if (!ok || !keep)
		unlink(out + 1);

	return ok;
}

/* run "docker compose config -q" on FILE; its complaint into ERR */
static int compose_check(const char *dir, const char *file, char *err, size_t len)
{
	char out[PATH_MAX];
	char *argv[] = { "docker", "compose", "--project-directory", (char *)dir, "-f", (char *)file, "config", "-q", NULL };

	snprintf(out, sizeof(out), ">%s.err", file);
	setenv("DOCKER_CONFIG", DS_CLI, 1);

	return run_timed(argv, "docker compose", out, CHECK_WAIT, 0, err, len);
}

/* ----------------------------------------- what the saved stacks would create */

/*
 * GET docker/plans: for each saved stack, the services its compose file
 * would create, so the page can show them and their firewall rules while the
 * stack is down. {"NAME":{"s":[{"s":service,"n":container_name,"i":image,
 * "b":built here,"h":host network,"p":[{"t":target,"p":"published","r":proto}]}]},
 * ...}, or null for a stack whose file is missing or not valid.
 *
 * "docker compose config" takes most of a second on a router, so the result
 * is kept in DS_PLAN until the compose file or the .env beside it changes.
 * Only those fields are kept: the full config has the environment (passwords).
 */
#define DS_PLAN			DS "/plan"
#define PLAN_MAX		(32 * 1024)

static const char plan_jq[] =
	"{s: [.services // {} | to_entries[] | {s: .key, n: (.value.container_name // \"\"), i: (.value.image // \"\"),"
	" b: (.value.build != null), h: ((.value.network_mode // \"\") == \"host\"),"
	" p: [(.value.ports // [])[] | select((.published // \"\") != \"\") | {t: .target, p: (.published | tostring), r: (.protocol // \"tcp\")}]}]}";

/* what the plan was made from: the files and their times and sizes; "" if there is no compose file */
static void plan_source(const char *root, const char *name, char *file, size_t flen, char *key, size_t klen)
{
	char env[PATH_MAX];
	struct stat a, b;

	key[0] = 0;
	if (!compose_path(root, name, file, flen) || stat(file, &a) != 0)
		return;
	snprintf(env, sizeof(env), "%s/stacks/%s/.env", root, name);
	if (stat(env, &b) != 0)
		memset(&b, 0, sizeof(b));
	snprintf(key, klen, "%s %ld %ld %ld %ld", file, (long)a.st_mtime, (long)a.st_size, (long)b.st_mtime, (long)b.st_size);
}

/* DS_PLAN/NAME.json up to date ("null" if the file is not valid); 0 if there is no compose file */
static int plan_update(const char *root, const char *name)
{
	char dir[PATH_MAX], file[PATH_MAX], key[PATH_MAX + 96], old[PATH_MAX + 96];
	char kpath[128], jpath[128], cfg[128], out[140], err[256];
	char *cargv[] = { "docker", "compose", "--project-name", (char *)name, "--project-directory", dir, "-f", file,
			  "config", "--format", "json", "-o", cfg, NULL };
	char *jargv[] = { "jq", "-c", (char *)plan_jq, cfg, NULL };
	int ok;

	plan_source(root, name, file, sizeof(file), key, sizeof(key));
	if (!key[0])
		return 0;

	snprintf(kpath, sizeof(kpath), DS_PLAN "/%s.key", name);
	snprintf(jpath, sizeof(jpath), DS_PLAN "/%s.json", name);
	if ((f_read_string(kpath, old, sizeof(old)) > 0) && (strcmp(old, key) == 0) && f_exists(jpath))
		return 1;

	mkdir(DS, 0755);
	mkdir(DS_PLAN, 0700);
	snprintf(dir, sizeof(dir), "%s/stacks/%s", root, name);
	snprintf(cfg, sizeof(cfg), DS_PLAN "/%s.cfg", name);
	snprintf(out, sizeof(out), ">" DS_PLAN "/%s.out", name);
	setenv("DOCKER_CONFIG", DS_CLI, 1);

	ok = run_timed(cargv, "docker compose", out, CHECK_WAIT, 0, err, sizeof(err));
	if (ok) {
		snprintf(out, sizeof(out), ">" DS_PLAN "/%s.new", name);
		ok = run_timed(jargv, "jq", out, CHECK_WAIT, 1, err, sizeof(err));
	}
	unlink(cfg);	/* the full config, environment and all */

	if (!ok || (f_size(out + 1) > PLAN_MAX) || (rename(out + 1, jpath) != 0)) {
		unlink(out + 1);
		f_write_string(jpath, "null", 0, 0600);
	}
	/* also when it failed: tried again only once the file changes */
	f_write_string(kpath, key, 0, 0600);

	return 1;
}

static void get_plans(void)
{
	char root[PATH_MAX], name[NAME_MAX_LEN + 1], jpath[128];
	char *list, *p, *buf;
	size_t n, len;
	int have_root, first = 1;

	have_root = data_root(root, sizeof(root));
	list = strdup(nvram_safe_get("docker_stacks"));

	send_header(200, NULL, mime_json, 0);
	web_puts("{");

	/* docker_stacks: NAME<MODE<DESC>... */
	for (p = list; p && *p; p += n + (p[n] == '>')) {
		n = strcspn(p, ">");
		len = strcspn(p, "<>");
		if ((len == 0) || (len > NAME_MAX_LEN))
			continue;
		memcpy(name, p, len);
		name[len] = 0;
		if (!valid_name(name))
			continue;

		web_printf("%s\"%s\":", (first ? "" : ","), name);
		first = 0;

		buf = NULL;
		snprintf(jpath, sizeof(jpath), DS_PLAN "/%s.json", name);
		if (have_root && plan_update(root, name) && (f_read_alloc_string(jpath, &buf, PLAN_MAX) > 0) && (buf[0] == '{'))
			web_puts(buf);
		else
			web_puts("null");
		free(buf);
	}

	web_puts("}");
	free(list);
}

/* name, content, check: write stacks/NAME/compose.yaml if "docker compose config" accepts it */
static void post_compose(void)
{
	const char *name = webcgi_safeget("name", "");
	const char *content = webcgi_safeget("content", "");
	int check_only = atoi(webcgi_safeget("check", "0"));
	char root[PATH_MAX], dir[PATH_MAX], file[PATH_MAX], tmp[PATH_MAX], err[1024];
	size_t len = strlen(content);

	if (!valid_name(name)) {
		reply_error("bad stack name");
		return;
	}
	if (len > COMPOSE_MAX) {
		reply_error("the file is too big");
		return;
	}
	if (!data_root(root, sizeof(root))) {
		reply_error("Docker storage is not available yet");
		return;
	}

	snprintf(dir, sizeof(dir), "%s/stacks", root);
	mkdir(dir, 0755);
	snprintf(dir, sizeof(dir), "%s/stacks/%s", root, name);
	if ((mkdir(dir, 0755) != 0) && (errno != EEXIST)) {
		reply_error("cannot create the stack folder");
		return;
	}

	/* keeps whichever file name the stack already uses */
	if (!compose_path(root, name, file, sizeof(file)))
		snprintf(file, sizeof(file), "%s/compose.yaml", dir);
	snprintf(tmp, sizeof(tmp), "%s/.compose.new.yaml", dir);

	if (f_write(tmp, content, len, 0, 0600) != (int)len) {
		reply_error("cannot write the file");
		return;
	}

	if (!compose_check(dir, tmp, err, sizeof(err))) {
		unlink(tmp);
		reply_error(err);
		return;
	}

	if (check_only) {
		unlink(tmp);
		reply_ok();
		return;
	}

	chmod(tmp, 0644);
	if (rename(tmp, file) != 0) {
		unlink(tmp);
		reply_error("cannot save the file");
		return;
	}

	reply_ok();
}

/*
 * action=purge: a stack's data, before the page takes it off the list. The
 * page offers it only for a stack with no containers left, so this is quick
 * and done here rather than by the worker. "docker compose down --volumes" by
 * project name alone (no file, so a broken compose file is no obstacle)
 * removes the volumes Compose made for it, and any container or network left;
 * external volumes and folders it mounts from elsewhere are not touched. Then
 * stacks/NAME goes, with the stack's log, last result and cached plan.
 */
static void post_purge(const char *name)
{
	char root[PATH_MAX], dir[PATH_MAX], out[128], err[1024], path[160];
	char *cargv[] = { "docker", "compose", "--project-name", (char *)name, "down", "--remove-orphans", "--volumes", NULL };
	char *rargv[] = { "rm", "-rf", "--", dir, NULL };

	if (!data_root(root, sizeof(root)) || root[0] != '/') {
		reply_error("Docker storage is not available");
		return;
	}
	snprintf(path, sizeof(path), DS_STACK "/%s.busy", name);
	if (f_exists(path)) {
		reply_error("an action is still running for this stack");
		return;
	}

	snprintf(out, sizeof(out), ">" DS_STACK "/%s.purge", name);
	setenv("DOCKER_CONFIG", DS_CLI, 1);
	if (!run_timed(cargv, "docker compose", out, PURGE_WAIT, 0, err, sizeof(err))) {
		reply_error(err);
		return;
	}

	snprintf(dir, sizeof(dir), "%s/stacks/%s", root, name);
	if (d_exists(dir) && !run_timed(rargv, "rm", out, PURGE_WAIT, 0, err, sizeof(err))) {
		reply_error(err[0] ? err : "could not delete the folder");
		return;
	}

	snprintf(path, sizeof(path), DS_LOG "/%s.log", name);
	unlink(path);
	snprintf(path, sizeof(path), DS_STACK "/%s.result", name);
	unlink(path);
	snprintf(path, sizeof(path), DS_PLAN "/%s.json", name);
	unlink(path);
	snprintf(path, sizeof(path), DS_PLAN "/%s.key", name);
	unlink(path);

	logmsg(LOG_INFO, "docker: stack %s: deleted its data (%s)", name, dir);
	reply_ok();
}

static void post_stack(void)
{
	const char *action = webcgi_safeget("action", "");
	const char *name = webcgi_safeget("name", "");
	char *argv[] = { "dockerctl", "stack", (char *)action, (char *)name, NULL };

	if (strcmp(action, "up") && strcmp(action, "down") && strcmp(action, "restart") && strcmp(action, "pull") && strcmp(action, "update") && strcmp(action, "purge")) {
		reply_error("bad action");
		return;
	}
	if (!valid_name(name)) {
		reply_error("bad stack name");
		return;
	}
	if (strcmp(action, "purge") == 0) {
		post_purge(name);
		return;
	}

	/* only queues it; the worker runs it and the page polls docker/state.
	 * dockerctl exits 2: no such stack in docker_stacks, 3: no worker */
	switch (_eval(argv, NULL, 0, NULL)) {
	case 0:
		break;
	case 2:
		reply_error("This stack is not saved yet: press Save at the bottom of the page first");
		return;
	case 3:
		reply_error("Docker is not running");
		return;
	default:
		reply_error("could not queue the action");
		return;
	}

	reply_ok();
}

static void post_ctl(void)
{
	const char *action = webcgi_safeget("action", "");
	const char *id = webcgi_safeget("id", "");
	char path[160];

	if (!valid_id(id)) {
		reply_error("bad container id");
		return;
	}

	if (strcmp(action, "start") == 0 || strcmp(action, "restart") == 0) {
		snprintf(path, sizeof(path), "/containers/%s/%s", id, action);
		proxy_action("POST", path);
	}
	else if (strcmp(action, "stop") == 0) {
		snprintf(path, sizeof(path), "/containers/%s/stop?t=10", id);
		proxy_action("POST", path);
	}
	else if (strcmp(action, "remove") == 0) {
		/* the container only; its named volumes stay */
		snprintf(path, sizeof(path), "/containers/%s?force=1", id);
		proxy_action("DELETE", path);
	}
	else
		reply_error("bad action");
}

/* one image, by ID; the page picks the ones no container or saved stack uses */
static void post_prune(void)
{
	const char *id = webcgi_safeget("id", "");
	char path[96];

	if (!valid_id(id)) {
		reply_error("bad image id");
		return;
	}

	/* force: an image with several tags can only be removed so; with no
	 * container using it there is nothing else force would override */
	snprintf(path, sizeof(path), "/images/%s?force=1", id);
	proxy_action("DELETE", path);
}

/* ------------------------------------------------------------- handlers */

/* docker/compose: the form can be far bigger than wi_generic's 32 KB limit */
void wi_docker_compose(char *url, int len, char *boundary)
{
	static char *buf = NULL;

	if (post != 1)
		return;

	if (len >= COMPOSE_POST_MAX) {
		logmsg(LOG_WARNING, "docker: compose file POST too big");
		exit(1);
	}

	free(buf);
	if ((buf = malloc(len + 1)) == NULL) {
		logmsg(LOG_CRIT, "Unable to allocate post buffer");
		exit(1);
	}
	if (web_read_x(buf, len) < 0)
		exit(1);
	buf[len] = 0;
	webcgi_init(buf);

	check_id(url);
}

/* GET docker/..., and POST docker/compose */
void wo_docker(char *url)
{
	if (strncmp(url, DOCKER_PREFIX, sizeof(DOCKER_PREFIX) - 1) != 0) {
		fail(404, "not found\n");
		return;
	}
	url += sizeof(DOCKER_PREFIX) - 1;

	if (post) {
		if (strcmp(url, "compose") == 0)
			post_compose();
		else
			fail(400, "read-only\n");
		return;
	}

	if (strcmp(url, "state") == 0)
		get_state();
	else if (strcmp(url, "ps") == 0)
		proxy_get("/containers/json?all=1");
	else if (strcmp(url, "info") == 0)
		proxy_get("/info");
	else if (strcmp(url, "images") == 0)
		proxy_get("/images/json");
	else if (strcmp(url, "stats") == 0)
		get_stats();
	else if (strcmp(url, "log") == 0)
		get_log();
	else if (strcmp(url, "clog") == 0)
		get_clog();
	else if (strcmp(url, "compose") == 0)
		get_compose();
	else if (strcmp(url, "parts") == 0)
		get_parts();
	else if (strcmp(url, "plans") == 0)
		get_plans();
	else
		fail(404, "not found\n");
}

/* POST docker/stack | docker/ctl | docker/prune (_http_id checked by wi_generic) */
void wo_docker_post(char *url)
{
	if (!post) {
		fail(400, "POST only\n");
		return;
	}
	if (strncmp(url, DOCKER_PREFIX, sizeof(DOCKER_PREFIX) - 1) != 0) {
		fail(404, "not found\n");
		return;
	}
	url += sizeof(DOCKER_PREFIX) - 1;

	if (strcmp(url, "stack") == 0)
		post_stack();
	else if (strcmp(url, "ctl") == 0)
		post_ctl();
	else if (strcmp(url, "prune") == 0)
		post_prune();
	else
		fail(404, "not found\n");
}
