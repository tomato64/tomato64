/*
 * ctrld.c
 *
 * Copyright (C) 2026 FreshTomato
 * https://freshtomato.org/
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of
 * the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston,
 * MA 02111-1307 USA
 *
 */


#include "rc.h"
#include <grp.h>
#include <pwd.h>
#include <sys/wait.h>
#include <unistd.h>

/* needed by logmsg() */
#define LOGMSG_DISABLE		DISABLE_SYSLOG_OSM
#define LOGMSG_NVDEBUG		"ctrld_debug"

#define CTRLD_BIN		"/usr/sbin/ctrld"
#define CTRLD_CONFIGDIR		"/etc/ctrld"
#define CTRLD_CONFIG		"/etc/ctrld/ctrld.toml"
#define CTRLD_CONFIGTMP		"/etc/ctrld/ctrld.toml.new"
#define CTRLD_LOGDIR		"/var/log/ctrld"
#define CTRLD_LOGFILE		"/var/log/ctrld/ctrld.log"

pid_t pid_ctrld = -1;


/* Reject TOML metacharacters and whitespace in an upstream endpoint. */
static int valid_endpoint(const char *s)
{
	const unsigned char *p = (const unsigned char *)s;

	if (!*s || strlen(s) > 255)
		return 0;

	for (; *p; ++p) {
		if (*p <= 32 || *p >= 127 || *p == '"' || *p == '\\')
			return 0;
	}
	return 1;
}

static const char *valid_choice(const char *s, const char *a, const char *b, const char *c, const char *d, const char *fallback)
{
	if (!strcmp(s, a) || !strcmp(s, b) || !strcmp(s, c) || !strcmp(s, d))
		return s;

	return fallback;
}

/*
 * Do not make /var/log writable by nobody. ctrld writes and rotates in its
 * private directory. The same ownership is required for /etc/ctrld
 * because ctrld may replace its config atomically while starting.
 */
static int ctrld_prepare_private_dir(const char *path)
{
	struct stat st;

	if (lstat(path, &st) != 0) {
		if (errno != ENOENT || mkdir(path, 0700) != 0)
			return -1;
	}
	else if (!S_ISDIR(st.st_mode)) {
		errno = ENOTDIR;
		return -1;
	}
	/* Root owns the directory while staging files, preventing symlink races */
	if (chown(path, 0, 0) != 0 || chmod(path, 0700) != 0)
		return -1;

	return 0;
}

static int ctrld_prepare_file_log(uid_t uid, gid_t gid)
{
	struct stat st;
	int fd;

	if (ctrld_prepare_private_dir(CTRLD_LOGDIR) != 0)
		return -1;

	fd = open(CTRLD_LOGFILE, O_WRONLY | O_CREAT | O_APPEND | O_NOFOLLOW, 0600);
	if (fd < 0)
		return -1;
	if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_nlink != 1 || fchown(fd, uid, gid) != 0 || fchmod(fd, 0600) != 0) {
		close(fd);
		errno = EACCES;
		return -1;
	}
	if (close(fd) != 0 || chown(CTRLD_LOGDIR, uid, gid) != 0)
		return -1;


	return 0;
}

/* Fork/exec with the actual ctrld PID: no su, shell or logging bridge */
static int ctrld_spawn_unprivileged(char *const argv[], uid_t uid, gid_t gid, pid_t *outpid)
{
	int errpipe[2], saved_errno = 0, fd, maxfd, flags;
	pid_t pid;
	ssize_t n;

	if (pipe(errpipe) != 0)
		return -1;

	/* Keep the error pipe independent of stdin/stdout/stderr */
	if (errpipe[1] <= STDERR_FILENO) {
		int newfd = fcntl(errpipe[1], F_DUPFD, 3);
		if (newfd < 0) {
			saved_errno = errno;
			close(errpipe[0]);
			close(errpipe[1]);
			errno = saved_errno;
			return -1;
		}
		close(errpipe[1]);
		errpipe[1] = newfd;
	}
	flags = fcntl(errpipe[1], F_GETFD);
	if (flags < 0 || fcntl(errpipe[1], F_SETFD, flags | FD_CLOEXEC) != 0) {
		saved_errno = errno;
		close(errpipe[0]);
		close(errpipe[1]);
		errno = saved_errno;
		return -1;
	}

	pid = fork();
	if (pid < 0) {
		saved_errno = errno;
		close(errpipe[0]);
		close(errpipe[1]);
		errno = saved_errno;
		return -1;
	}

	if (pid == 0) {
		close(errpipe[0]);
		signal(SIGTERM, SIG_DFL);
		signal(SIGINT, SIG_DFL);
		signal(SIGHUP, SIG_DFL);
		signal(SIGCHLD, SIG_DFL);
		if (setsid() < 0)
			goto child_failed;

		fd = open("/dev/null", O_RDWR);
		if (fd < 0)
			goto child_failed;
		if (dup2(fd, STDIN_FILENO) < 0 || dup2(fd, STDOUT_FILENO) < 0 || dup2(fd, STDERR_FILENO) < 0)
			goto child_failed;
		if (fd > STDERR_FILENO)
			close(fd);

		maxfd = (int)sysconf(_SC_OPEN_MAX);
		if (maxfd < 3 || maxfd > 4096)
			maxfd = 4096;
		for (fd = 3; fd < maxfd; ++fd)
			if (fd != errpipe[1])
				close(fd);

		if (setgroups(0, NULL) != 0 || setgid(gid) != 0 || setuid(uid) != 0)
			goto child_failed;

		umask(0077);
		if (setenv("HOME", CTRLD_CONFIGDIR, 1) != 0 || chdir("/") != 0)
			goto child_failed;

		execv(CTRLD_BIN, argv);

child_failed:
		saved_errno = errno;
		(void)write(errpipe[1], &saved_errno, sizeof(saved_errno));
		_exit(127);
	}

	close(errpipe[1]);
	do {
		n = read(errpipe[0], &saved_errno, sizeof(saved_errno));
	} while (n < 0 && errno == EINTR);
	close(errpipe[0]);

	if (n != 0) {
		int read_errno = errno;
		(void)waitpid(pid, NULL, 0);
		errno = (n == sizeof(saved_errno)) ? saved_errno : (n < 0 ? read_errno : EIO);
		return -1;
	}
	*outpid = pid;
	return 0;
}

void start_ctrld(void)
{
	FILE *fp;
	struct passwd *pw;
	struct group *gr;
	uid_t uid;
	gid_t gid;
	const char *protocol, *endpoint, *bootstrap, *ip_stack, *log_level;
	char *argv[] = { "ctrld", "run", "--config", CTRLD_CONFIG, NULL };
	int fd, port, file_logging, write_failed;

	if (dns_backend_active() != DNS_BACKEND_CTRLD)
		return;
	if (serialize_restart("ctrld", 1))
		return;

	pw = getpwnam("nobody");
	if (!pw || pw->pw_uid == 0 || pw->pw_gid == 0) {
		logmsg(LOG_ERR, "ctrld: nobody account unavailable");
		return;
	}
	uid = pw->pw_uid;
	gid = pw->pw_gid;
	gr = getgrnam("nobody");
	if (gr && gr->gr_gid != 0)
		gid = gr->gr_gid;

	protocol = valid_choice(nvram_safe_get("ctrld_protocol"), "doh", "dot", "doh3", "doq", "doh");
	endpoint = nvram_safe_get("ctrld_endpoint");
	if (!valid_endpoint(endpoint) || ((!strcmp(protocol, "doh") || !strcmp(protocol, "doh3")) && strncmp(endpoint, "https://", 8))) {
		logmsg(LOG_ERR, "ctrld: invalid upstream endpoint");
		return;
	}

	bootstrap = nvram_safe_get("ctrld_bootstrap_ip");
	if (*bootstrap) {
		struct in_addr ip4;
#ifdef TCONFIG_IPV6
		struct in6_addr ip6;
#endif
		if (inet_pton(AF_INET, bootstrap, &ip4) != 1
#ifdef TCONFIG_IPV6
		    && inet_pton(AF_INET6, bootstrap, &ip6) != 1
#endif
		) {
			logmsg(LOG_ERR, "ctrld: invalid bootstrap IP");
			return;
		}
	}

	ip_stack = valid_choice(nvram_safe_get("ctrld_ip_stack"), "v4", "v6", "both", "split", "v4");
	log_level = valid_choice(nvram_safe_get("ctrld_log"), "debug", "info", "warn", "error", "info");
	port = nvram_get_int("ctrld_port");
	if (port < 1 || port > 65535)
		port = 5354;

	file_logging = nvram_get_int("ctrld_filelog") == 1;
	if (file_logging && ctrld_prepare_file_log(uid, gid) != 0) {
		logmsg(LOG_WARNING, "ctrld: file logging disabled: %s", strerror(errno));
		file_logging = 0; /* DNS must work even if logging storage fails */
	}

	if (ctrld_prepare_private_dir(CTRLD_CONFIGDIR) != 0) {
		logmsg(LOG_ERR, "ctrld: preparing config directory failed: %s", strerror(errno));
		return;
	}
	/* Prepare the new file as root, then hand it over before exec */
	if (unlink(CTRLD_CONFIGTMP) != 0 && errno != ENOENT) {
		logmsg(LOG_ERR, "ctrld: removing stale config temp file failed");
		return;
	}
	fd = open(CTRLD_CONFIGTMP, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
	if (fd < 0 || (fp = fdopen(fd, "w")) == NULL) {
		if (fd >= 0)
			close(fd);

		logmsg(LOG_ERR, "ctrld: opening config temp file failed: %s", strerror(errno));
		return;
	}

	fprintf(fp,
	        "[service]\n"
	        "intercept_mode = \"off\"\n"
	        "log_level = \"%s\"\n", log_level);
	if (file_logging)
		fprintf(fp,
		        "log_path = \"%s\"\n"
		        "log_max_size_mb = 1\n"
		        "log_max_backups = 2\n", CTRLD_LOGFILE);
	fprintf(fp,
	        "cache_enable = false\n"
	        "discover_mdns = false\n"
	        "discover_arp = false\n"
	        "leak_on_upstream_failure = false\n"
	        "\n[upstream.0]\n"
	        "type = \"%s\"\n"
	        "endpoint = \"%s\"\n"
	        "ip_stack = \"%s\"\n"
	        "timeout = 5000\n",
	        protocol, endpoint, ip_stack);
	if (*bootstrap)
		fprintf(fp, "bootstrap_ip = \"%s\"\n", bootstrap);
	fprintf(fp,
	        "\n[listener.0]\n"
	        "ip = \"127.0.0.1\"\n"
	        "port = %d\n", port);

	write_failed = 0;
	if (fflush(fp) != 0)
		write_failed = 1;
	if (fchown(fd, uid, gid) != 0 || fchmod(fd, 0600) != 0)
		write_failed = 1;
	if (fclose(fp) != 0)
		write_failed = 1;
	if (write_failed) {
		logmsg(LOG_ERR, "ctrld: failed writing configuration");
		unlink(CTRLD_CONFIGTMP);
		return;
	}

	if (rename(CTRLD_CONFIGTMP, CTRLD_CONFIG) != 0 || chown(CTRLD_CONFIGDIR, uid, gid) != 0) {
		logmsg(LOG_ERR, "ctrld: failed installing writable configuration: %s", strerror(errno));
		unlink(CTRLD_CONFIGTMP);
		return;
	}

	if (ctrld_spawn_unprivileged(argv, uid, gid, &pid_ctrld) != 0) {
		logmsg(LOG_ERR, "ctrld: cannot start as nobody: %s", strerror(errno));
		return;
	}
	sleep(1);

	if (pidof("ctrld") > 0)
		logmsg(LOG_INFO, "ctrld started as nobody:nobody");
	else {
		logmsg(LOG_ERR, "starting ctrld failed - check configuration ...");
		pid_ctrld = -1;
	}
}

void stop_ctrld(void)
{
	pid_t pid;

	if (serialize_restart("ctrld", 0))
		return;

	pid = pidof("ctrld");

	killall_tk_period_wait("ctrld", 50);

	if (pid > 0)
		logmsg(LOG_INFO, "ctrld stopped");

	pid_ctrld = -1;
	unlink(CTRLD_CONFIG);
}
