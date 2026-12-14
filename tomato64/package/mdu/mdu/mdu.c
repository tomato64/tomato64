/*
 *
 * MDU -- Mini DDNS Updater
 * Copyright (C) 2007-2009 Jonathan Zarate
 *
 * Licensed under GNU GPL v2 or later versions.
 *
 * Fixes/updates (C) 2018 - 2026 pedro
 * https://freshtomato.org/
 *
 */


#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <syslog.h>
#include <stdarg.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <ctype.h>
#include <netdb.h>

#include <bcmnvram.h>
#include <shutils.h>
#include <shared.h>

#ifdef USE_LIBCURL
 #include <curl/curl.h>
#else
 #include "mssl.h"
#endif

#define VERSION			"2.2"
#define AGENT			"curl/8.20.0"
#define MAX_OPTION_LENGTH	256
#define BLOB_SIZE		(4 * 1024)
#define HALF_BLOB		(BLOB_SIZE >> 1)
#define QUARTER_BLOB		(BLOB_SIZE >> 2)
#define DDNS_IP_CACHE		5 * 60 /* 5-minute cache for IP extracted by a given checker */
#define MDU_ROUTE_BUSY		-2
#define MDU_HTTP_BUSY		-3
#define MDU_EXIT_BUSY		4
#define MDU_ROUTE_LOCK_DIR	"/tmp/mdu-route-locks"

#define M_UNKNOWN_ERROR__D	"Unknown error (%d)."
#define M_UNKNOWN_RESPONSE__D	"Unknown response (%d)."
#define M_INVALID_HOST		"Invalid hostname."
#define M_INVALID_AUTH		"Invalid authentication."
#define M_INVALID_PARAM__D	"Invalid parameter (%d)."
#define M_INVALID_PARAM__S	"Invalid parameter (%s)."
#define M_TOOSOON		"Update was too soon or too frequent."
#define M_ERROR_GET_IP		"Error obtaining IP address."
#define M_ERROR_MEM_STREAM	"Failed to open memory stream."
#define M_ERROR_MEM_ALLOC	"Memory allocation failed."
#define M_SAME_IP		"The IP address is the same."
#define M_SAME_RECORD		"Record already up-to-date."
#define M_DOWN			"Server temporarily down or under maintenance."


#ifdef USE_LIBCURL
 FILE *curl_dfile = NULL;
 CURL *curl_handle = NULL;
 struct curl_slist *headers = NULL;
 char errbuf[CURL_ERROR_SIZE];
 char curl_err_str[512];
#endif

/* needed by logmsg() */
#define LOGMSG_DISABLE		0
#define LOGMSG_NVDEBUG		"mdu_debug"


char *blob = NULL;
char ifname[16];
static int mdu_http_force_af = 0;
static int mdu_addr_cache_cold = 0;
static int mdu_checking_ip = 0;
static int mdu_failover = 0;
char sPrefix[8];
int error_exitcode = 1;
int g_argc;
char **g_argv;

char *f_argv[32];
int f_argc = -1;

static void save_cookie(void);
static void error(const char *fmt, ...);

/* this should be in nvram so you can add/edit/remove checkers, but we have so little nvram it's impossible... */
static const char services4[][2][23] = { /* remember: the number in the third square bracket must be (len + 1) of the longest string */
/*	  service			path */
	{ "api.ipify.org",		"/"	},	/* txt */
	{ "checkip.amazonaws.com",	"/"	},	/* txt */
	{ "checkip.dyndns.org",		"/"	},	/* "<html><head><title>Current IP Check</title></head><body>Current IP Address: 1.2.3.4</body></html>" */
	{ "ipecho.net",			"/plain"},	/* txt */
	{ "trackip.net",		"/ip"	},	/* txt */
	{ "ip.changeip.com",		"/"	},	/* "1.2.3.4\n<!--IPADDR=1.2.3.4-->" */
	{ "ifconfig.co",		"/ip"	},	/* txt */
	{ "ident.me",			"/"	},	/* txt */
	{ "eth0.me",			"/"	},	/* txt */
	{ "myexternalip.com",		"/raw"	},	/* txt */
	{ "ip.tyk.nu",			"/"	},	/* txt */
	{ "wgetip.com",			"/"	},	/* txt */
	{ "ifconfig.me",		"/ip"	},	/* txt */
	{ "icanhazip.com",		"/"	}	/* txt */
};

#ifdef TCONFIG_IPV6
static const char services6[][2][23] = {
/*	  service			path */
	{ "api6.ipify.org",		"/"	},	/* txt */
	{ "6.ident.me",			"/"	},	/* txt */
	{ "v6.ident.me",		"/"	},	/* txt */
	{ "6.tnedi.me",			"/"	},	/* txt */
	{ "v6.api.ipinfo.io",		"/ip"	},	/* txt */
	{ "ipv6.icanhazip.com",	"/"		}	/* txt */
};
#endif

static int mdu_mwan_route_enabled(void)
{
	return (ifname[0] != '\0') && (mwan_active_num() > 1);
}

#if defined(USE_LIBCURL) || defined(TCONFIG_IPV6)
static int mdu_http_af(void)
{
	if (mdu_http_force_af)
		return mdu_http_force_af;

	if (mdu_failover || mdu_mwan_route_enabled())
		return AF_INET;

	return 0;
}
#endif /* USE_LIBCURL || TCONFIG_IPV6 */

static int mdu_addr_family(const char *ip, char *normalized, size_t normalized_sz)
{
	struct in_addr ipv4;
#ifdef TCONFIG_IPV6
	struct in6_addr ipv6;
#endif
	const void *src;
	int af;

	if (!ip)
		return 0;

	af = 0;
	src = NULL;

	if (inet_pton(AF_INET, ip, &ipv4) == 1) {
		af = AF_INET;
		src = &ipv4;
	}
#ifdef TCONFIG_IPV6
	else if (inet_pton(AF_INET6, ip, &ipv6) == 1) {
		af = AF_INET6;
		src = &ipv6;
	}
#endif

	if (!af)
		return 0;

	if (normalized && ((normalized_sz == 0) || !inet_ntop(af, src, normalized, normalized_sz)))
		return 0;

	return af;
}

#ifdef TCONFIG_IPV6
static int mdu_ipv6_ddns_allowed(void)
{
	return (sPrefix[0] == '\0') || (strcmp(sPrefix, "wan") == 0);
}

static int mdu_ddns_auto_af(void)
{
	if (!mdu_failover && get_ipv6_service() && mdu_ipv6_ddns_allowed())
		return AF_INET6;

	return AF_INET;
}
#endif /* TCONFIG_IPV6 */

static int mdu_eval(const char *cmd, const char *path)
{
	char buf[256];
	char *argv[24];
	char *p, *arg;
	int argc, r;

	if (strlcpy(buf, cmd, sizeof(buf)) >= sizeof(buf)) {
		logmsg(LOG_ERR, "%s: command truncated", __FUNCTION__);
		return -1;
	}

	argc = 0;
	p = buf;
	while ((arg = strsep(&p, " \t")) != NULL) {
		if (*arg == '\0')
			continue;

		if (argc >= ((int)ASIZE(argv) - 1)) {
			logmsg(LOG_ERR, "%s: too many arguments: %s", __FUNCTION__, cmd);
			return -1;
		}
		argv[argc++] = arg;
	}
	argv[argc] = NULL;

	r = _eval(argv, path, 0, NULL);
	if (r != 0)
		logmsg(LOG_ERR, "%s: route cmd failed rc=%d: %s", __FUNCTION__, r, cmd);

	return r;
}

/*
 * This is a per-request route lease, not a global route template. The
 * delete command must use the gateway and interface captured at add time.
 */
typedef struct {
	char delete_cmd[256];
	int installed;
	int lock_fd;
} mdu_route_t;

/*
 * A lock belongs to the destination, not a DDNS slot. Never unlink
 * these files: another process might already be waiting on the inode.
 * F_SETLK does not wait, and POSIX locks are released on process exit.
 */
static int mdu_route_lock(const char *ip, mdu_route_t *route)
{
	char path[80];
	struct stat st;
	struct flock fl;
	int fd, n, err;

	if ((mkdir(MDU_ROUTE_LOCK_DIR, 0700) != 0) && (errno != EEXIST))
		goto fail;
	if ((lstat(MDU_ROUTE_LOCK_DIR, &st) != 0) || !S_ISDIR(st.st_mode) ||
	    (st.st_uid != geteuid()) || (st.st_mode & 0077))
		goto fail;

	n = snprintf(path, sizeof(path), "%s/%s", MDU_ROUTE_LOCK_DIR, ip);
	if ((n < 0) || ((size_t)n >= sizeof(path)))
		goto fail;
	fd = open(path, O_RDWR | O_CREAT | O_NOFOLLOW, 0600);
	if (fd < 0)
		goto fail;
	if ((fstat(fd, &st) != 0) || !S_ISREG(st.st_mode) ||
	    (st.st_uid != geteuid()) || (st.st_mode & 0022) ||
	    (fcntl(fd, F_SETFD, FD_CLOEXEC) != 0)) {
		close(fd);
		goto fail;
	}

	memset(&fl, 0, sizeof(fl));
	fl.l_type = F_WRLCK;
	fl.l_whence = SEEK_SET;
	if (fcntl(fd, F_SETLK, &fl) != 0) {
		err = errno;
		close(fd);
		if ((err == EACCES) || (err == EAGAIN))
			return MDU_ROUTE_BUSY;
		goto fail;
	}

	route->lock_fd = fd;
	return 0;

fail:
	logmsg(LOG_ERR, "%s: cannot acquire lock for %s", __FUNCTION__, ip);
	return -1;
}

static void mdu_route_unlock(mdu_route_t *route)
{
	if (route->lock_fd >= 0) {
		close(route->lock_fd);
		route->lock_fd = -1;
	}
}

/* Reject existing host routes, including routes with a different metric. */
static int mdu_route_conflict(const char *ip)
{
	char path[] = "/tmp/mdu-hostroute.XXXXXX";
	char cmd[128];
	FILE *fp;
	int fd, ret, c;

	fd = mkstemp(path);
	if (fd < 0)
		return -1;
	close(fd);
	if (snprintf(cmd, sizeof(cmd), "ip -4 route show table main exact %s/32", ip) >= (int)sizeof(cmd)) {
		unlink(path);
		return -1;
	}
	ret = mdu_eval(cmd, path);
	fp = (ret == 0) ? fopen(path, "r") : NULL;
	if (!fp) {
		unlink(path);
		return -1;
	}
	c = fgetc(fp);
	if (ferror(fp))
		ret = -1;
	fclose(fp);
	unlink(path);
	if (ret != 0)
		return -1;
	return c != EOF;
}

/* Returns 1 if pinned, 0 if not required, -1 if routing failed. */
static int mdu_route_add(const char *ip, mdu_route_t *route)
{
	char add_cmd[256], args[160], key[32];
	const char *gateway;
	struct in_addr addr;
	int n, proto;

	memset(route, 0, sizeof(*route));
	route->lock_fd = -1;
	if (!mdu_mwan_route_enabled() || mdu_addr_family(ip, NULL, 0) != AF_INET)
		return 0;

	proto = sPrefix[0] ? get_wanx_proto(sPrefix) : WP_DISABLED;
	if (!sPrefix[0] || proto == WP_PPPOE || proto == WP_PPTP || proto == WP_L2TP || proto == WP_PPP3G) {
		n = snprintf(args, sizeof(args), "dev %s metric 50000 proto 98", ifname);
	}
	else {
		n = snprintf(key, sizeof(key), "%s_gateway_get", sPrefix);
		if ((n < 0) || ((size_t)n >= sizeof(key)))
			return -1;
		gateway = nvram_safe_get(key);
		if ((inet_pton(AF_INET, gateway, &addr) != 1) || (addr.s_addr == INADDR_ANY)) {
			n = snprintf(key, sizeof(key), "%s_gateway", sPrefix);
			if ((n < 0) || ((size_t)n >= sizeof(key)))
				return -1;
			gateway = nvram_safe_get(key);
		}
		if ((inet_pton(AF_INET, gateway, &addr) == 1) && (addr.s_addr != INADDR_ANY))
			n = snprintf(args, sizeof(args), "via %s dev %s metric 50000 proto 98", gateway, ifname);
		else if (proto == WP_LTE)
			n = snprintf(args, sizeof(args), "dev %s metric 50000 proto 98", ifname);
		else {
			logmsg(LOG_ERR, "%s: no usable gateway for %s on %s", __FUNCTION__, sPrefix, ifname);
			return -1;
		}
	}
	if ((n < 0) || ((size_t)n >= sizeof(args)))
		return -1;

	n = snprintf(add_cmd, sizeof(add_cmd), "ip -4 route add %s/32 %s", ip, args);
	if ((n < 0) || ((size_t)n >= sizeof(add_cmd)))
		return -1;
	n = snprintf(route->delete_cmd, sizeof(route->delete_cmd), "ip -4 route del %s/32 %s", ip, args);
	if ((n < 0) || ((size_t)n >= sizeof(route->delete_cmd)))
		return -1;

	/* Serialize check/add/use/delete for this exact IPv4 destination. */
	n = mdu_route_lock(ip, route);
	if (n != 0)
		return n;
	/* Reclaim an orphaned MDU route under the destination lock */
	n = mdu_route_conflict(ip);
	if (n > 0) {
		snprintf(args, sizeof(args), "ip -4 route flush table main exact %s/32 proto 98", ip);
		n = (mdu_eval(args, NULL) == 0) ? mdu_route_conflict(ip) : -1;
	}
	/* Never replace routes owned by another protocol */
	if (n != 0) {
		logmsg(LOG_WARNING, "%s: conflicting/unknown host route to %s", __FUNCTION__, ip);
		mdu_route_unlock(route);
		return -1;
	}
	if (mdu_eval(add_cmd, NULL) != 0) {
		mdu_route_unlock(route);
		return -1;
	}
	route->installed = 1;
	return 1;
}

static void mdu_route_del(mdu_route_t *route)
{
	if (route->installed) {
		mdu_eval(route->delete_cmd, NULL);
		route->installed = 0;
	}
	mdu_route_unlock(route);
}

static int check_stop(void)
{
	char buf[8];

	return (f_read(MDU_STOP_FN, buf, sizeof(buf)) >  0); /* check if we have to stop */
}

static void trimamp(char *s)
{
	size_t n;

	n = strlen(s);
	if ((n > 0) && (s[--n] == '&'))
		s[n] = '\0';
}

static void mdu_appendf(char *buf, size_t buf_sz, const char *fmt, ...)
{
	va_list args;
	size_t len;
	int r;

	if ((buf == NULL) || (buf_sz == 0))
		error("request truncated");

	len = strlen(buf);
	if (len >= buf_sz)
		error("request truncated");

	va_start(args, fmt);
	r = vsnprintf(buf + len, buf_sz - len, fmt, args);
	va_end(args);

	if ((r < 0) || ((size_t)r >= (buf_sz - len)))
		error("request truncated");
}

static int mdu_parse_host_port(const char *host, unsigned int ssl, char *name, size_t name_sz, int *port)
{
	char *colon;
	int parsed_port;

	if ((!host) || (!name) || (name_sz == 0) || (!port))
		return -1;

	if (strlcpy(name, host, name_sz) >= name_sz) {
		logmsg(LOG_ERR, "%s: hostname truncated", __FUNCTION__);
		return -1;
	}

	parsed_port = ssl ? 443 : 80;

	if (name[0] == '[') {
		char *end = strchr(name, ']');

		if (!end)
			return -1;

		if (end[1] == ':' && end[2] != '\0')
			parsed_port = atoi(end + 2);

		*end = '\0';
		memmove(name, name + 1, strlen(name));
	}
	else if ((colon = strrchr(name, ':')) != NULL && strchr(name, ':') == colon) {
		*colon = '\0';
		parsed_port = atoi(colon + 1);
	}

	if (name[0] == '\0')
		return -1;

	*port = parsed_port;

	return 0;
}

static const char *get_option(const char *name)
{
	char *p, *key_end, *entry, *value;
	int i, n;
	size_t entry_len;
	FILE *f;
	const char *c;
	char s[384];

	if (f_argc < 0) {
		f_argc = 0;
		if ((c = get_option("conf")) != NULL) {
			if ((f = fopen(c, "r")) != NULL) {
				while (fgets(s, sizeof(s), f)) {
					p = s;

					/* trim leading whitespace */
					while (*p && isspace((unsigned char)*p))
						++p;

					if ((*p == '\0') || (*p == '#')) /* blank line or comment */
						continue;

					/* trim trailing whitespace (handles \n and \r\n) */
					key_end = p + strlen(p) - 1;
					while (key_end > p && isspace((unsigned char)*key_end))
						--key_end;

					*(key_end + 1) = '\0';

					/* optional -- prefix */
					if ((p[0] == '-') && (p[1] == '-'))
						p += 2;

					/* find end of key (first whitespace) */
					key_end = p;
					while (*key_end && !isspace((unsigned char)*key_end))
						++key_end;

					if (*key_end == '\0') /* empty option - ignore */
						continue;

					*key_end = '\0';
					value = key_end + 1;
					while (*value && isspace((unsigned char)*value))
						++value;

					if (*value == '\0') /* key with only spaces after it */
						continue;

					if (strlen(value) >= MAX_OPTION_LENGTH)
						exit(88);

					entry_len = strlen(p) + 1 + strlen(value) + 1;
					entry = malloc(entry_len);
					if (!entry) {
						fclose(f);
						error(M_ERROR_MEM_ALLOC);
					}
					snprintf(entry, entry_len, "%s %s", p, value);

					f_argv[f_argc++] = entry;
					if ((unsigned int)f_argc >= ASIZE(f_argv))
						break;
				}
				fclose(f);
			}
		}
	}

	n = strlen(name);
	for (i = 0; i < f_argc; ++i) {
		c = f_argv[i];
		if ((strncmp(c, name, n) == 0) && (c[n] == ' '))
			return c + n + 1;
	}

	for (i = 0; i < g_argc; ++i) {
		p = g_argv[i];
		if ((p[0] == '-') && (p[1] == '-')) {
			if (strcmp(p + 2, name) == 0) {
				++i;
				if ((i >= g_argc) || (strlen(g_argv[i]) >= MAX_OPTION_LENGTH))
					break;

				return g_argv[i];
			}
		}
	}

	return NULL;
}

static const char *get_option_required(const char *name)
{
	const char *p;

	if ((p = get_option(name)) != NULL)
		return p;

	logmsg(LOG_ERR, "required option --%s is missing", name);
	fprintf(stderr, "Required option --%s is missing.\n", name);

	exit(2);
}

static const char *get_option_or(const char *name, const char *alt)
{
	return get_option(name) ? : alt;
}

static int get_option_onoff(const char *name, int def)
{
	const char *p;

	if ((p = get_option(name)) == NULL)
		return def;
	if ((strcmp(p, "on") == 0) || (strcmp(p, "1") == 0))
		return 1;
	if ((strcmp(p, "off") == 0) || (strcmp(p, "0") == 0))
		return 0;

	logmsg(LOG_ERR, "--%s requires the value off/on or 0/1", name);
	fprintf(stderr, "--%s requires the value off/on or 0/1.\n", name);

	exit(2);
}

static void save_msg(const char *s)
{
	const char *path;

	if ((path = get_option("msg")) != NULL)
		f_write_string(path, s, FW_NEWLINE, 0);
}

static void error(const char *fmt, ...)
{
	va_list args;
	char s[128];

	va_start(args, fmt);
	vsnprintf(s, sizeof(s), fmt, args);
	s[sizeof(s) - 1] = 0;
	va_end(args);

	logmsg(LOG_ERR, "%s", s);
	printf("%s\n", s);
	save_msg(s);

	exit(error_exitcode);
}

static void mdu_route_busy_exit(void)
{
	const char *msg = "DDNS route temporarily busy; retry later.";

	logmsg(LOG_INFO, "%s", msg);
	printf("%s\n", msg);
	save_msg(msg);
	exit(MDU_EXIT_BUSY);
}

static void success_msg(const char *msg, const unsigned int do_exit)
{
	save_cookie();

	logmsg(LOG_DEBUG, "*** %s: msg=[%s]", __FUNCTION__, msg);
	printf("%s\n", msg);
	save_msg(msg);

	if (do_exit == 1)
		exit(0);
}

static void success(void)
{
	success_msg("Update successful.", 1);
}

static const char *get_dump_name(void)
{
	return get_option("dump");
}

#ifdef USE_LIBCURL
static int curl_dump_cb(CURL *handle, curl_infotype type, char *data, size_t size, void *userptr)
{
	FILE *stream = (FILE *)userptr;
	const char *prefix;
	char *in, *out;
	unsigned char c;
	unsigned int is_info = 0;
	size_t i;
	struct tm *stm;
	time_t now;
	char t_buf[20];

	/* add timestamp */
	time(&now);
	stm = localtime(&now);
	memset(t_buf, 0, sizeof(t_buf));
	strftime(t_buf, sizeof(t_buf), "%b %d %H:%M:%S ", stm);

	switch (type) {
		case CURLINFO_HEADER_OUT:
			prefix = "=> H ";
			break;
		case CURLINFO_DATA_OUT:
			prefix = "=> D ";
			break;
		case CURLINFO_HEADER_IN:
			prefix = "<= H ";
			break;
		case CURLINFO_DATA_IN:
			prefix = "<= D ";
			break;
		case CURLINFO_TEXT:
			prefix = "== I ";
			is_info = 1;
			break;
		default:
			return 0;
	}

	/* pretty up a bit (remove carriage returns and process data in chunks) */
	for (in = out = data; in < data + size; ++in) {
		if (*in != '\r') {
			*out = *in;
			++out;
		}
	}

	/* adjust the size after removing '\r' */
	size = out - data;

	if (size > 0 && data[size - 1] == '\n')
		size -= 1;
	if (size > 0 && is_info && data[size - 1] == ':')
		size -= 1;

	/* write timestamp and prefix to file */
	fputs(t_buf, stream);
	fputs(prefix, stream);

	/* loop over the data and print it */
	for (i = 0; i < size; ++i) {
		c = data[i];
		if (c == '\n') {
			fputc('\n', stream);
			fputs(t_buf, stream);
			fputs(prefix, stream);
		}
		else /* if character is printable (0x20 - 0x7E), print it, otherwise print '.' */
			fputc((c >= 0x20 && c < 0x80) ? c : '.', stream);
	}

	/* end with a newline */
	fputc('\n', stream);

	return 0;
}

static void curl_cleanup()
{
	if (headers) {
		curl_slist_free_all(headers);
		headers = NULL;
	}

	if (curl_dfile) {
		fclose(curl_dfile);
		curl_dfile = NULL;
	}

	if (curl_handle) {
		curl_easy_cleanup(curl_handle);
		curl_handle = NULL;
	}

	curl_global_cleanup();
}

static void curl_setup(const unsigned int ssl)
{
	CURLsslset result;
	const char *dump;
	unsigned int curl_sslerr = 1;

#ifdef USE_WOLFSSL
	result = curl_global_sslset(CURLSSLBACKEND_WOLFSSL, NULL, NULL);
#else
	result = curl_global_sslset(CURLSSLBACKEND_OPENSSL, NULL, NULL);
#endif
	if ((result == CURLSSLSET_OK) || (result == CURLSSLSET_TOO_LATE))
		curl_sslerr = 0;

	if (curl_global_init(CURL_GLOBAL_ALL) || !(curl_handle = curl_easy_init()))
		error("libcurl initialization failure.");

#ifndef TCONFIG_STUBBY
	/*
	 * This build does not ship a CA bundle/store, so certificate verification
	 * cannot be enabled here. Builds with CA support rely on libcurl defaults:
	 * CURLOPT_SSL_VERIFYPEER=1 and CURLOPT_SSL_VERIFYHOST=2.
	 */
	curl_easy_setopt(curl_handle, CURLOPT_SSL_VERIFYPEER, 0L);
#endif
	curl_easy_setopt(curl_handle, CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt(curl_handle, CURLOPT_MAXREDIRS, 3L);
	curl_easy_setopt(curl_handle, CURLOPT_CONNECTTIMEOUT, 5L);
	curl_easy_setopt(curl_handle, CURLOPT_TIMEOUT, 20L);
	curl_easy_setopt(curl_handle, CURLOPT_VERBOSE, 1L);
	curl_easy_setopt(curl_handle, CURLOPT_ERRORBUFFER, errbuf);
	switch (mdu_http_af()) {
	case AF_INET:
		curl_easy_setopt(curl_handle, CURLOPT_IPRESOLVE, CURL_IPRESOLVE_V4);
		break;
#ifdef TCONFIG_IPV6
	case AF_INET6:
		curl_easy_setopt(curl_handle, CURLOPT_IPRESOLVE, CURL_IPRESOLVE_V6);
		break;
#endif
	}

	if ((dump = get_dump_name()) != NULL) {
		if ((curl_dfile = fopen(dump, "a")) != NULL) {
			curl_easy_setopt(curl_handle, CURLOPT_DEBUGFUNCTION, curl_dump_cb);
			curl_easy_setopt(curl_handle, CURLOPT_DEBUGDATA, (void *)curl_dfile);
		}
	}

	if (ssl) {
		curl_easy_setopt(curl_handle, CURLOPT_DEFAULT_PROTOCOL, "https");
		if (curl_sslerr) {
			curl_cleanup();
			error("SSL failure with libcurl.");
		}
	}
	else
		curl_easy_setopt(curl_handle, CURLOPT_DEFAULT_PROTOCOL, "http");
}

static struct curl_slist *curl_headers(const char *header)
{
	const char *start, *end;
	struct curl_slist *tmp;
	char *line;
	size_t line_len;

	headers = NULL;

	if (!header)
		return NULL;

	start = header;
	while (*start) {
		end = strchr(start, '\n');
		if (end)
			line_len = end - start;
		else
			line_len = strlen(start);

		if (line_len && (start[line_len - 1] == '\r'))
			line_len--;

		if (line_len) {
			line = malloc(line_len + 1);
			if (!line) {
				curl_cleanup();
				error(M_ERROR_MEM_ALLOC);
			}

			memcpy(line, start, line_len);
			line[line_len] = '\0';

			tmp = curl_slist_append(headers, line);
			free(line);
			if (tmp == NULL) {
				curl_cleanup();
				error("libcurl header failure.");
			}

			headers = tmp;
		}

		if (!end)
			break;

		start = end + 1;
	}

	return headers;
}

static int mdu_resolve_ip(const unsigned int ssl, const char *host, char *ip_buf, size_t ip_buf_sz, char *resolve_buf, size_t resolve_buf_sz)
{
	struct addrinfo hints;
	struct addrinfo *result;
	struct addrinfo *rp;
	struct sockaddr_in *sin;
	char name[512];
	char cport[12];
	int port;
	int r;
	int ok;

	if ((!ip_buf) || (ip_buf_sz == 0) || (!resolve_buf) || (resolve_buf_sz == 0))
		return -1;

	ip_buf[0] = '\0';
	resolve_buf[0] = '\0';
	result = NULL;
	ok = 0;

	if (mdu_parse_host_port(host, ssl, name, sizeof(name), &port) != 0) {
		logmsg(LOG_ERR, "%s: invalid host [%s]", __FUNCTION__, host ? host : "NULL");
		return -1;
	}

	snprintf(cport, sizeof(cport), "%d", port);

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;

	r = getaddrinfo(name, cport, &hints, &result);
	if (r != 0) {
		snprintf(curl_err_str, sizeof(curl_err_str), "getaddrinfo error (%d) - %s.", r, gai_strerror(r));
		logmsg(LOG_ERR, "%s: error - (%s)", __FUNCTION__, curl_err_str);
		return -1;
	}

	for (rp = result; rp != NULL; rp = rp->ai_next) {
		if (rp->ai_family != AF_INET)
			continue;

		sin = (struct sockaddr_in *)rp->ai_addr;
		if (!inet_ntop(AF_INET, &sin->sin_addr, ip_buf, ip_buf_sz)) {
			ip_buf[0] = '\0';
			continue;
		}

		if ((size_t)snprintf(resolve_buf, resolve_buf_sz, "%s:%d:%s", name, port, ip_buf) >= resolve_buf_sz) {
			logmsg(LOG_ERR, "%s: CURLOPT_RESOLVE entry truncated", __FUNCTION__);
			ip_buf[0] = '\0';
			resolve_buf[0] = '\0';
			continue;
		}

		ok = 1;
		break;
	}

	freeaddrinfo(result);

	if (!ok) {
		snprintf(curl_err_str, sizeof(curl_err_str), "Cannot resolve IPv4 address for %s.", name);
		logmsg(LOG_ERR, "%s: error - (%s)", __FUNCTION__, curl_err_str);
		return -1;
	}

	logmsg(LOG_DEBUG, "*** %s: OUT IP=[%s]", __FUNCTION__, ip_buf);

	return 0;
}
#endif /* USE_LIBCURL */

#ifndef USE_LIBCURL
/*
 * Connect a socket within a bounded time while preserving its status flags.
 *
 * Returns 0 only after the connection has completed successfully. On failure,
 * returns -1 and preserves the relevant errno after restoring the socket's
 * original file status flags.
 */
static int mdu_connect_timeout(int fd, const struct sockaddr *addr, socklen_t len, int timeout)
{
	fd_set fds;
	struct timeval tv;
	int flags;
	socklen_t optlen;
	int optval;
	int r;
	int result = -1;
	int saved_errno = 0;

	/* save original flags and set non-blocking */
	if ((flags = fcntl(fd, F_GETFL, 0)) < 0 ||
	    fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
		logmsg(LOG_DEBUG, "*** %s: fcntl F_GETFL/F_SETFL failed on fd %d", __FUNCTION__, fd);
		return -1;
	}

	/* initiate non-blocking connect */
	if (connect(fd, addr, len) < 0) {
		if (errno != EINPROGRESS) {
			saved_errno = errno;
			logmsg(LOG_DEBUG, "*** %s: immediate connect failed on fd %d (errno=%d)", __FUNCTION__, fd, saved_errno);
			goto restore_flags;
		}
	}
	else {
		result = 0;
		goto restore_flags;
	}

	/* wait for connect completion */
	while (1) {
		tv.tv_sec = timeout;
		tv.tv_usec = 0;

		FD_ZERO(&fds);
		FD_SET(fd, &fds);

		r = select(fd + 1, NULL, &fds, NULL, &tv);
		if (r > 0) {
			optval = 0;
			optlen = sizeof(optval);

			if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &optval, &optlen) < 0) {
				saved_errno = errno;
				logmsg(LOG_DEBUG, "*** %s: getsockopt SO_ERROR failed on fd %d (errno=%d)", __FUNCTION__, fd, saved_errno);
				goto restore_flags;
			}
			if (optval != 0) {
				saved_errno = optval;
				logmsg(LOG_DEBUG, "*** %s: connect failed (SO_ERROR=%d) on fd %d", __FUNCTION__, saved_errno, fd);
				goto restore_flags;
			}

			result = 0;
			break;
		}
		else if (r == 0) {
			saved_errno = ETIMEDOUT;
			logmsg(LOG_DEBUG, "*** %s: connect timeout after %ds on fd %d", __FUNCTION__, timeout, fd);
			goto restore_flags;
		}
		else {
			if (errno == EINTR)
				continue;

			saved_errno = errno;
			logmsg(LOG_DEBUG, "*** %s: select error on fd %d (errno=%d)", __FUNCTION__, fd, saved_errno);
			goto restore_flags;
		}
	}

restore_flags:
	if (fcntl(fd, F_SETFL, flags) < 0) {
		logmsg(LOG_DEBUG, "*** %s: fcntl restore flags failed on fd %d", __FUNCTION__, fd);
		return -1;
	}

	if (result < 0) {
		errno = saved_errno;
		return -1;
	}

	logmsg(LOG_DEBUG, "*** %s: connect successful on fd %d", __FUNCTION__, fd);

	return 0;
}
#endif /* !USE_LIBCURL */

static long _http_req(const unsigned int ssl, int static_host, const char *host, const char *req, const char *query, const char *header, int auth, char *data, char **body)
{
	logmsg(LOG_DEBUG, "*** %s: IN host=[%s] query=[%s] ssl=[%d] header=[%s] auth=[%d] data=[%s] req=[%s] ifname=[%s]", __FUNCTION__, host, query, ssl, header, auth, data ? data : "NULL", req, ifname);

	/* always start with a valid empty body so callers can safely strstr/strchr */
	if (body)
		*body = "";

#ifdef USE_LIBCURL
	FILE *curl_wbuf = NULL;
	FILE *curl_rbuf = NULL;
	struct curl_slist *resolve = NULL;
	char url[HALF_BLOB];
	char ip[INET6_ADDRSTRLEN];
	char resolve_buf[512];
	CURLcode r;
	mdu_route_t ddns_route;
	int route_status;
	int trys;
	int stop = 0;
	long code = -1;
	headers = NULL;

	if (!static_host)
		host = get_option_or("server", host);

	/* build URL */
	if (snprintf(url, sizeof(url), "%s%s", host, query) >= (int)sizeof(url)) {
		logmsg(LOG_ERR, "%s: URL truncated", __FUNCTION__);
		return -1;
	}

	ip[0] = '\0';
	resolve_buf[0] = '\0';
	/* resolve IP for routing if MultiWAN */
	if (mdu_mwan_route_enabled()) {
		logmsg(LOG_DEBUG, "*** %s: resolving IPv4 of server %s ...", __FUNCTION__, host);
		if (mdu_resolve_ip(ssl, host, ip, sizeof(ip), resolve_buf, sizeof(resolve_buf)) == 0)
			logmsg(LOG_DEBUG, "*** %s: resolved IP=[%s]", __FUNCTION__, ip);
		else
			return code; /* couldn't resolve */
	}

	/* memory stream for response body */
	curl_wbuf = fmemopen(blob, BLOB_SIZE, "w");
	if (!curl_wbuf) {
		logmsg(LOG_ERR, M_ERROR_MEM_STREAM);
		return -2;
	}
	setbuf(curl_wbuf, NULL); /* disable buffering */

	curl_setup(ssl);

	curl_easy_setopt(curl_handle, CURLOPT_URL, url);

	if (resolve_buf[0] != '\0') {
		resolve = curl_slist_append(NULL, resolve_buf);
		if (!resolve) {
			fclose(curl_wbuf);
			if (curl_rbuf)
				fclose(curl_rbuf);
			curl_cleanup();
			error(M_ERROR_MEM_ALLOC);
		}
		curl_easy_setopt(curl_handle, CURLOPT_RESOLVE, resolve);
	}

	if (header)
		headers = curl_headers(header);
	else
		headers = curl_headers("User-Agent: " AGENT "\r\nCache-Control: no-cache");

	curl_easy_setopt(curl_handle, CURLOPT_HTTPHEADER, headers);

	if (ifname[0] != '\0')
		curl_easy_setopt(curl_handle, CURLOPT_INTERFACE, ifname);

	if (auth) {
		curl_easy_setopt(curl_handle, CURLOPT_USERNAME, get_option_required("user"));
		curl_easy_setopt(curl_handle, CURLOPT_PASSWORD, get_option_required("pass"));
		curl_easy_setopt(curl_handle, CURLOPT_HTTPAUTH, CURLAUTH_BASIC);
	}
	else
		curl_easy_setopt(curl_handle, CURLOPT_HTTPAUTH, CURLAUTH_NONE);

	curl_easy_setopt(curl_handle, CURLOPT_WRITEDATA, (void *)curl_wbuf);
	curl_easy_setopt(curl_handle, CURLOPT_READDATA, NULL);
	curl_easy_setopt(curl_handle, CURLOPT_INFILESIZE, 0L);
	curl_easy_setopt(curl_handle, CURLOPT_UPLOAD, 0L);
	curl_easy_setopt(curl_handle, CURLOPT_POSTFIELDS, NULL);
	curl_easy_setopt(curl_handle, CURLOPT_POSTFIELDSIZE, 0L);

	if (!strcmp(req, "POST")) {
		curl_easy_setopt(curl_handle, CURLOPT_POST, 1L);
		if (data) {
			curl_easy_setopt(curl_handle, CURLOPT_POSTFIELDS, data);
			curl_easy_setopt(curl_handle, CURLOPT_POSTFIELDSIZE, (long)strlen(data));
		}
	}
	else if (!strcmp(req, "GET"))
		curl_easy_setopt(curl_handle, CURLOPT_HTTPGET, 1L);
	else if (!strcmp(req, "PUT")) {
		if (data) { /* only cloudflare (for now) */
			curl_rbuf = fmemopen(data, strlen(data), "r");
			if (!curl_rbuf) {
				logmsg(LOG_ERR, M_ERROR_MEM_STREAM);
				fclose(curl_wbuf);
				curl_cleanup();
				return -2;
			}
			curl_easy_setopt(curl_handle, CURLOPT_READDATA, (void *)curl_rbuf);
			curl_easy_setopt(curl_handle, CURLOPT_INFILESIZE, (long)strlen(data));
		}
		curl_easy_setopt(curl_handle, CURLOPT_UPLOAD, 1L);
	}

	/* Never silently use a different WAN if host-route setup fails. */
	route_status = (ip[0] != '\0') ? mdu_route_add(ip, &ddns_route) : 0;
	if (route_status == MDU_ROUTE_BUSY) {
		/* No network request: let external IP checking use another server. */
		code = MDU_HTTP_BUSY;
		r = CURLE_COULDNT_CONNECT;
	}
	else if (route_status < 0) {
		r = CURLE_COULDNT_CONNECT;
		snprintf(errbuf, sizeof(errbuf), "cannot pin DDNS request to selected WAN");
	}
	else {
		for (trys = 4; trys > 0; --trys) {
			errbuf[0] = '\0';
			r = curl_easy_perform(curl_handle);
			stop = check_stop();
			if ((r != CURLE_COULDNT_CONNECT) || stop)
				break;
			sleep(2);
		}
	}
	if (route_status > 0)
		mdu_route_del(&ddns_route);

	if (route_status != MDU_ROUTE_BUSY)
		curl_easy_getinfo(curl_handle, CURLINFO_RESPONSE_CODE, &code);

	logmsg(LOG_DEBUG, "*** %s: response code=%ld", __FUNCTION__, code);

	if (route_status == MDU_ROUTE_BUSY) {
		/* Local contention is not a libcurl/network error. */
	}
	else if ((r == CURLE_OK) || (r == CURLE_RECV_ERROR)) { /* CURLE_RECV_ERROR needed for cloudflare */
		*body = blob;
		/* body is pointer into global blob - caller must NOT free it */
	}
	else {
		snprintf(curl_err_str, sizeof(curl_err_str), "libcurl error (%d) - %s.", r, errbuf[0] ? errbuf : curl_easy_strerror(r));
		logmsg(LOG_ERR, "%s: error - %s", __FUNCTION__, curl_err_str);
	}

	fclose(curl_wbuf);
	if (curl_rbuf)
		fclose(curl_rbuf);

	if (curl_dfile) {
		fputc('\n', curl_dfile);
		fflush(curl_dfile);
	}

	if (resolve) {
		curl_easy_setopt(curl_handle, CURLOPT_RESOLVE, NULL);
		curl_slist_free_all(resolve);
		resolve = NULL;
	}

	curl_cleanup();

	if (route_status == MDU_ROUTE_BUSY && !mdu_checking_ip)
		mdu_route_busy_exit();
	if (stop)
		error("Force stop.");

	return code;
#else /* !USE_LIBCURL */
	FILE *f = NULL;
	char addrstr[INET6_ADDRSTRLEN];
	char *request = NULL;
	char *httpv, *body_start;
	int port;
	char a[512];
	char *authbuf, *auth64;
	const char *user, *pass;
	size_t user_len, pass_len, auth_len, auth64_len;
	const char *c_ip, *c;
	long i;
	size_t header_len;
	int request_truncated = 0;
	struct addrinfo hints;
	struct addrinfo *result, *rp;
	struct timeval tv;
	struct tm *stm;
	time_t now;
	char cport[12], clen[32], buf[20];
	unsigned int trys;
	int sockfd = -1;
	mdu_route_t ddns_route;
	int route_status;
	int saw_busy = 0;
	int saw_failure = 0;
	int stop = 0;

	httpv = (strncmp(host, "updates.opendns.com", 19) == 0 || strncmp(host, "api.cloudflare.com", 18) == 0) ? "HTTP/1.1" : "HTTP/1.0";

	if (!static_host)
		host = get_option_or("server", host);

	/* build request header */
#define APPEND_REQUEST(s) \
	do { \
		if (strlcat(blob, (s), BLOB_SIZE) >= BLOB_SIZE) \
			request_truncated = 1; \
	} while (0)

	if (strlcpy(blob, req, BLOB_SIZE) >= BLOB_SIZE)
		request_truncated = 1;
	APPEND_REQUEST(" ");
	APPEND_REQUEST(query);
	APPEND_REQUEST(" ");
	APPEND_REQUEST(httpv);
	APPEND_REQUEST("\r\nHost: ");
	APPEND_REQUEST(host);
	APPEND_REQUEST("\r\nConnection: close\r\n");

	if (!header) {
		APPEND_REQUEST("User-Agent: " AGENT "\r\nCache-Control: no-cache\r\n");
		if (data)
			APPEND_REQUEST("Content-Type: application/x-www-form-urlencoded\r\n");
	}

	if (auth) {
		user = get_option_required("user");
		pass = get_option_required("pass");
		user_len = strlen(user);
		pass_len = strlen(pass);

		if (user_len > (size_t) - 1 - pass_len - 2) {
			logmsg(LOG_ERR, "%s: authentication data too long", __FUNCTION__);
			return -1;
		}

		auth_len = user_len + 1 + pass_len;
		if (auth_len > ((((size_t) - 1) - 1) / 4) * 3) {
			logmsg(LOG_ERR, "%s: authentication data too long", __FUNCTION__);
			return -1;
		}
		auth64_len = ((auth_len + 2) / 3) * 4 + 1;

		authbuf = malloc(auth_len + 1);
		auth64 = malloc(auth64_len);
		if (!authbuf || !auth64) {
			free(authbuf);
			free(auth64);
			logmsg(LOG_ERR, "%s: malloc failed", __FUNCTION__);
			return -1;
		}

		snprintf(authbuf, auth_len + 1, "%s:%s", user, pass);
		i = base64_encode(authbuf, auth64, auth_len);
		if ((i < 0) || ((size_t)i >= auth64_len)) {
			free(authbuf);
			free(auth64);
			logmsg(LOG_ERR, "%s: base64 encoding failed", __FUNCTION__);
			return -1;
		}
		auth64[i] = '\0';

		APPEND_REQUEST("Authorization: Basic ");
		APPEND_REQUEST(auth64);
		APPEND_REQUEST("\r\n");

		free(authbuf);
		free(auth64);
	}

	if (header) {
		header_len = strlen(header);
		APPEND_REQUEST(header);
		if ((header_len == 0) || (header[header_len - 1] != '\n'))
			APPEND_REQUEST("\r\n");
	}

	if (data) {
		snprintf(clen, sizeof(clen), "Content-Length: %zu\r\n", strlen(data));
		APPEND_REQUEST(clen);
	}

	APPEND_REQUEST("\r\n");
	if (data)
		APPEND_REQUEST(data);

#undef APPEND_REQUEST

	if (request_truncated) {
		logmsg(LOG_ERR, "%s: request header truncated", __FUNCTION__);
		return -1;
	}

	/* duplicate for sending */
	request = strdup(blob);
	if (!request) {
		logmsg(LOG_ERR, "%s: strdup failed", __FUNCTION__);
		return -1;
	}

	/* parse port */
	if (mdu_parse_host_port(host, ssl, a, sizeof(a), &port) != 0) {
		free(request);
		return -1;
	}

	memset(&hints, 0, sizeof(hints));
#ifdef TCONFIG_IPV6
	hints.ai_family = mdu_http_af() ? mdu_http_af() : AF_UNSPEC;
#else
	hints.ai_family = AF_INET;
#endif
	hints.ai_socktype = SOCK_STREAM;

	{
		struct in_addr ipv4_addr;
#ifdef TCONFIG_IPV6
		struct in6_addr ipv6_addr;
#endif

		if ((hints.ai_family != AF_INET6) && (inet_pton(AF_INET, a, &ipv4_addr) == 1)) {
			hints.ai_family = AF_INET;
			hints.ai_flags = AI_NUMERICHOST;
		}
#ifdef TCONFIG_IPV6
		else if ((hints.ai_family != AF_INET) && (inet_pton(AF_INET6, a, &ipv6_addr) == 1)) {
			hints.ai_family = AF_INET6;
			hints.ai_flags = AI_NUMERICHOST;
		}
#endif
	}

	snprintf(cport, sizeof(cport), "%d", port);

	for (trys = 4; trys > 0; --trys) {
		logmsg(LOG_DEBUG, "*** %s: attempt %d", __FUNCTION__, 5 - trys);

		result = NULL;
		if (getaddrinfo(a, cport, &hints, &result) != 0) {
			saw_failure = 1;
			sleep(2);
			continue;
		}

		for (rp = result; rp != NULL; rp = rp->ai_next) {
			sockfd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
			if (sockfd == -1) {
				saw_failure = 1;
				continue;
			}

			if (ifname[0] != '\0') {
				struct ifreq ifr;
				memset(&ifr, 0, sizeof(ifr));
				strlcpy(ifr.ifr_name, ifname, sizeof(ifr.ifr_name));
				if (setsockopt(sockfd, SOL_SOCKET, SO_BINDTODEVICE, &ifr, sizeof(ifr)) < 0) {
					logmsg(LOG_DEBUG, "*** %s: bind to device %s failed", __FUNCTION__, ifname);
					close(sockfd);
					saw_failure = 1;
					continue;
				}
			}

			/* add route */
#ifdef TCONFIG_IPV6
			c_ip = inet_ntop(rp->ai_family,
			                 rp->ai_family == AF_INET ?
			                 (void *)&((struct sockaddr_in *)rp->ai_addr)->sin_addr :
			                 (void *)&((struct sockaddr_in6 *)rp->ai_addr)->sin6_addr,
			                 addrstr, sizeof(addrstr));
#else
			c_ip = inet_ntop(rp->ai_family, &(((struct sockaddr_in *)rp->ai_addr)->sin_addr),
			                 addrstr, sizeof(addrstr));
#endif
			route_status = c_ip ? mdu_route_add(c_ip, &ddns_route) : 0;
			if (route_status == MDU_ROUTE_BUSY) {
				close(sockfd);
				sockfd = -1;
				if (!mdu_checking_ip) {
					freeaddrinfo(result);
					free(request);
					mdu_route_busy_exit();
				}
				saw_busy = 1;
				continue;
			}
			if (route_status < 0) {
				close(sockfd);
				sockfd = -1;
				saw_failure = 1;
				continue;
			}

			logmsg(LOG_DEBUG, "*** %s: [%s][%s] - connecting ...", __FUNCTION__, c_ip ? c_ip : "unknown", cport);

			if (mdu_connect_timeout(sockfd, rp->ai_addr, rp->ai_addrlen, 10) == 0) {
				logmsg(LOG_DEBUG, "*** %s: connected!", __FUNCTION__);
				freeaddrinfo(result);
				goto connected;
			}

			/* del route */
			if (route_status > 0)
				mdu_route_del(&ddns_route);

			close(sockfd);
			sockfd = -1;
			saw_failure = 1;

			stop = check_stop();
			if (stop)
				break;
		}

		if (result)
			freeaddrinfo(result);
		if (stop || (saw_busy && !saw_failure))
			break;

		sleep(2);
	}

	free(request);
	if (stop)
		error("Force stop.");

	return (saw_busy && !saw_failure) ? MDU_HTTP_BUSY : -1;

connected:
	logmsg(LOG_DEBUG, "*** %s: connected:", __FUNCTION__);

	stop = check_stop();
	if (stop) {
		close(sockfd);
		if (route_status > 0)
			mdu_route_del(&ddns_route);
		free(request);
		error("Force stop.");
	}

	/* timeouts */
	tv.tv_sec = 10;
	tv.tv_usec = 0;
	setsockopt(sockfd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
	setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

	/* SSL or plain */
	if (ssl) {
		mssl_init(NULL, NULL);
		f = ssl_client_fopen_name(sockfd, a);
	}
	else
		f = fdopen(sockfd, "r+");

	if (!f) {
		logerr(__FUNCTION__, __LINE__, "error opening");
		close(sockfd);
		if (route_status > 0)
			mdu_route_del(&ddns_route);
		free(request);
		return -1;
	}

	/* send request */
	i = strlen(request);
	if (fwrite(request, 1, i, f) != (size_t)i) {
		logerr(__FUNCTION__, __LINE__, "error writing");
		fclose(f);
		if (route_status > 0)
			mdu_route_del(&ddns_route);
		free(request);
		return -1;
	}
	logmsg(LOG_DEBUG, "*** %s: sent request", __FUNCTION__);

	/* read response */
	i = fread(blob, 1, BLOB_SIZE - 1, f);
	blob[i >= 0 ? i : 0] = '\0'; /* null-terminate the string */

	fclose(f);
	if (route_status > 0)
		mdu_route_del(&ddns_route);

	/* make dump */
	if ((c = get_dump_name()) != NULL) {
		if ((f = fopen(c, "a")) != NULL) {
			time(&now);
			stm = localtime(&now);
			memset(buf, 0, sizeof(buf));
			strftime(buf, sizeof(buf), "%b %d %H:%M:%S", stm);

			fprintf(f, "[%s -> %s:%d]\nREQUEST =>\n", buf, a, port);
			fputs(request, f);
			fputs("REPLY <=\n", f);
			fputs(blob, f);
			fputs("\nEND\n\n", f);
			fclose(f);
		}
	}

	free(request);

	/* parse response code and body */
	i = -1;
	body_start = NULL;
	if (sscanf(blob, "HTTP/1.%*d %ld", &i) == 1 && i >= 100 && i <= 999) {
		if ((body_start = strstr(blob, "\r\n\r\n")) != NULL)
			body_start += 4;
		else if ((body_start = strstr(blob, "\n\n")) != NULL)
			body_start += 2;
	}

	if (body_start && body)
		*body = body_start;

	return i;
#endif /* USE_LIBCURL */
}

static long http_req(const unsigned int ssl, int static_host, const char *host, const char *get, const char *header, int auth, char **body)
{
	return _http_req(ssl, static_host, host, "GET", get, header, auth, NULL, body);
}

static int read_tmaddr(const char *name, long *tm, char *addr, size_t addr_sz)
{
	char s[192];
	char parsed_addr[INET6_ADDRSTRLEN];
	char extra[2];

	logmsg(LOG_DEBUG, "*** %s: IN cachename: %s", __FUNCTION__, name);

	if ((addr == NULL) || (addr_sz == 0))
		return 0;

	memset(s, 0, sizeof(s)); /* reset */

	if (f_read_string(name, s, sizeof(s)) > 0) {
		if (sscanf(s, "%ld,%45s%1s", tm, parsed_addr, extra) == 2) {
			logmsg(LOG_DEBUG, "*** %s: tm=%ld addr=%s", __FUNCTION__, *tm, parsed_addr);

			if (*tm > 0 && mdu_addr_family(parsed_addr, addr, addr_sz))
				return 1;
		}
		else
			logmsg(LOG_DEBUG, "*** %s: unknown=%s", __FUNCTION__, s);
	}

	return 0;
}

static void set_addr_cache_name(char *cache_name, size_t cache_name_sz, int want_af)
{
	strlcpy(cache_name, get_option_required("addrcache"), cache_name_sz);
#ifdef TCONFIG_IPV6
	strlcat(cache_name, (want_af == AF_INET6) ? ".6" : ".4", cache_name_sz);
#endif
}

static void replace_path_token(char *path, size_t path_sz, char *token, size_t token_len, const char *value)
{
	size_t off, cur_len, tail_len, value_len;

	if ((path == NULL) || (token == NULL) || (value == NULL))
		return;

	off = token - path;
	cur_len = strlen(path);
	if ((off > cur_len) || (token_len > (cur_len - off)))
		return;

	value_len = strlen(value);
	tail_len = cur_len - off - token_len;

	if ((off + value_len + tail_len) >= path_sz)
		error(M_INVALID_PARAM__S, "url");

	memmove(path + off + value_len, path + off + token_len, tail_len + 1);
	memcpy(path + off, value, value_len);
}

#ifdef TCONFIG_IPV6
static int custom_url_uses_ip6(void)
{
	const char *service;
	const char *url;
	const char *host;
	const char *path;

	service = get_option("service");
	if (!service || ((strcmp(service, "wget") != 0) && (strcmp(service, "custom") != 0)))
		return 0;

	url = get_option("url");
	if (!url)
		return 0;

	if (strncasecmp(url, "https://", 8) == 0)
		host = url + 8;
	else if (strncasecmp(url, "http://", 7) == 0)
		host = url + 7;
	else
		return 0;

	path = strchr(host, '/');
	return path && (strstr(path, "@IP6") != NULL);
}
#endif

static const char *get_address_checked(int want_af)
{
	char *body;
	const char (*services)[2][23];
	char *p, *end;
	char s[192];
	char cache_name[128];
	char normalized[64];
	static char addr[64];
	long ut, et, expire, code;
	int af;
	int rows, service_num, n, i, j, temp, max_tries, busy_tries = 0;
#ifdef TCONFIG_IPV6
	int indices[(ASIZE(services4) > ASIZE(services6)) ? ASIZE(services4) : ASIZE(services6)];
	char saved_ifname[sizeof(ifname)];
#else
	int indices[ASIZE(services4)];
#endif
	size_t len;

	/* Failover uses one fresh IPv4 checker result per invocation */
	if (mdu_failover && addr[0])
		return addr;

#ifdef USE_LIBCURL
	curl_err_str[0] = '\0';
#endif
	ut = get_uptime();
	services = services4;
	rows = ASIZE(services4);
	service_num = 0;

#ifdef TCONFIG_IPV6
	saved_ifname[0] = '\0';
	if (want_af == AF_INET6) {
		services = services6;
		rows = ASIZE(services6);

		/*
		 * IPv6 is router-wide in Tomato; do not reuse IPv4 MultiWAN
		 * binding/routing logic for checker calls.
		 */
		if (ifname[0] != '\0') {
			strlcpy(saved_ifname, ifname, sizeof(saved_ifname));
			ifname[0] = '\0';
		}
	}
#endif

	if (!mdu_failover) {
		set_addr_cache_name(cache_name, sizeof(cache_name), want_af);
		if (!f_exists(cache_name))
			mdu_addr_cache_cold = 1;

		if (read_tmaddr(cache_name, &et, addr, sizeof(addr))) {
			if ((et > ut) && ((et - ut) <= DDNS_IP_CACHE) && (mdu_addr_family(addr, NULL, 0) == want_af)) {
#ifdef TCONFIG_IPV6
				if (saved_ifname[0] != '\0')
					strlcpy(ifname, saved_ifname, sizeof(ifname));
#endif
				logmsg(LOG_DEBUG, "*** %s: OUT using cached address %s from %s (expires in %ld s)", __FUNCTION__, addr, cache_name, (et - ut));
				return addr;
			}
		}
	}

	/* Fisher-Yates shuffle */
	for (i = 0; i < rows; i++) indices[i] = i;
	srand(time(NULL) ^ (unsigned int)ut ^ (unsigned int)getpid());
	for (i = rows - 1; i > 0; i--) {
		j = rand() % (i + 1);
		temp = indices[i];
		indices[i] = indices[j];
		indices[j] = temp;
	}

	max_tries = (rows < 5) ? rows : 5; /* try 5 times on different checkers, if no response it means (probably) WAN is down - wait */

	for (n = 0; n < max_tries; n++) {
		service_num = indices[n];

		body = NULL;
#ifdef USE_LIBCURL
		curl_err_str[0] = '\0';
#endif
		mdu_http_force_af = want_af;
		mdu_checking_ip = 1;
		code = http_req(1, 1, services[service_num][0], services[service_num][1], NULL, 0, &body); /* use ssl */
		mdu_checking_ip = 0;
		mdu_http_force_af = 0;

		if (code == MDU_HTTP_BUSY) {
			++busy_tries;
			continue; /* use another checker without waiting for the route */
		}

		if (code == 200 && body) {
			/* body points to global blob - no free needed */
			if ((p = strstr(body, "Address:")) != NULL) /* dyndns */
				p += 8;
			else /* the rest */
				p = body;

			while (*p && isspace((unsigned char)*p))
				++p;

			if (*p == '\0')
				continue;

			end = p + strcspn(p, " \t\r\n<");
			len = end - p;

			if ((len == 0) || (len >= sizeof(addr))) {
				logmsg(LOG_WARNING, "%s: invalid length from %s", __FUNCTION__, services[service_num][0]);
				continue;
			}

			/* copy with null-termination */
			memcpy(addr, p, len);
			addr[len] = '\0';

			/* strip square brackets for IPv6 if present */
			if (addr[0] == '[') {
				memmove(addr, addr + 1, len);
				len--;
				addr[len] = '\0';
			}
			if (len > 0 && addr[len - 1] == ']')
				addr[len - 1] = '\0';

			/* validate, normalize and keep only the requested family */
			af = mdu_addr_family(addr, normalized, sizeof(normalized));
			if (af == want_af) {
				if (!mdu_failover) {
					expire = ut + DDNS_IP_CACHE;
					snprintf(s, sizeof(s), "%ld,%s", expire, normalized);
					f_write_string(cache_name, s, 0, 0);
					logmsg(LOG_DEBUG, "*** %s: detected %s via %s, cached as %s until %ld", __FUNCTION__, normalized, services[service_num][0], s, expire);
				}
				else
					logmsg(LOG_DEBUG, "*** %s: detected %s via %s", __FUNCTION__, normalized, services[service_num][0]);

				strlcpy(addr, normalized, sizeof(addr));
#ifdef TCONFIG_IPV6
				if (saved_ifname[0] != '\0')
					strlcpy(ifname, saved_ifname, sizeof(ifname));
#endif
				return addr;
			}

			logmsg(LOG_WARNING, "%s: unexpected address from %s: %s", __FUNCTION__, services[service_num][0], addr);
		}
	}

#ifdef TCONFIG_IPV6
	if (saved_ifname[0] != '\0')
		strlcpy(ifname, saved_ifname, sizeof(ifname));
#endif

	/* A pure lock collision is not a DDNS/network failure. */
	if (busy_tries == max_tries)
		mdu_route_busy_exit();

	/* all attempts failed */
#ifdef USE_LIBCURL
	if (curl_err_str[0]) {
		logmsg(LOG_DEBUG, "*** %s: %s (%s) after %d attempts", __FUNCTION__, curl_err_str, services[service_num][0], n);
		error(curl_err_str);
	}
#endif
	logmsg(LOG_DEBUG, "*** %s: %s (%s) after %d attempts", __FUNCTION__, M_ERROR_GET_IP, services[service_num][0], n);
	error(M_ERROR_GET_IP);

	return NULL;
}

static const char *get_address(int required)
{
	const char *c;

	/* addr is present in the config */
	if ((c = get_option("addr")) != NULL) {
		/* do not use custom IP address, run IP checker */
		if (*c == '@') {
#ifdef TCONFIG_IPV6
			return get_address_checked(mdu_ddns_auto_af());
#else
			return get_address_checked(AF_INET);
#endif
		}

		return c;
	}

	return required ? get_option_required("addr") : NULL;
}

static const char *get_address4(int required)
{
	const char *c;

	if ((c = get_option("addr")) != NULL) {
		if (*c == '@')
			return get_address_checked(AF_INET);

		if (mdu_addr_family(c, NULL, 0) != AF_INET)
			error(M_INVALID_PARAM__S, "addr");

		return c;
	}

	return required ? get_option_required("addr") : NULL;
}

#ifdef TCONFIG_IPV6
static const char *get_address6(void)
{
	if (mdu_failover)
		error("IPv6 is not supported with MultiWAN failover.");

	if (!get_ipv6_service())
		error("IPv6 DDNS is disabled.");

	if (!mdu_ipv6_ddns_allowed())
		error("IPv6 DDNS is supported only on the first WAN.");

	return get_address_checked(AF_INET6);
}
#endif /* TCONFIG_IPV6 */

static const char *get_update_address(int required)
{
	const char *service;

	service = get_option("service");
	if (service && (strcmp(service, "heipv6tb") == 0))
		return get_address4(required);

#ifdef TCONFIG_IPV6
	if (custom_url_uses_ip6())
		return get_address6();
#endif
	return get_address(required);
}

static void append_addr_value(char *buffer, size_t buffer_sz, const char *format, const char *addr)
{
	size_t len;

	if (addr == NULL)
		return;

	len = strlen(buffer);
	if (len >= buffer_sz)
		error("request truncated");

	mdu_appendf(buffer, buffer_sz, format, addr);
}

static void append_addr_option(char *buffer, size_t buffer_sz, const char *format)
{
	append_addr_value(buffer, buffer_sz, format, get_address(0));
}

static void append_addr4_option(char *buffer, size_t buffer_sz, const char *format)
{
	append_addr_value(buffer, buffer_sz, format, get_address4(0));
}

/*
	DNS Update API
	http://www.dyndns.com/developers/specs/

	---

	DynDNS:
		http: 80, 8245
		https: 443

	http://test:test@members.dyndns.org/nic/update?system=dyndns&hostname=test.shacknet.nu

	GET /nic/update?
	    system=statdns&
	    hostname=yourhost.ourdomain.ext,yourhost2.dyndns.org&
	    myip=ipaddress&
	    wildcard=OFF&
	    mx=mail.exchanger.ext&
	    backmx=NO&
	    offline=NO
	    HTTP/1.0
	Host: members.dyndns.org
	Authorization: Basic username:pass
	User-Agent: Company - Device - Version Number
*/
static void update_dua(const char *type, const unsigned int ssl, const char *server, const char *path, int reqhost, int addr_af)
{
	const char *p;
	char query[2048];
	long r;
	char *body;
	int saved_http_af;

	query[0] = '\0';

	/* +opt */
	mdu_appendf(query, sizeof(query), "%s?", path ? path : get_option_required("path"));

	/* +opt */
	if (type)
		mdu_appendf(query, sizeof(query), "system=%s&", type);

	/* +opt */
	p = reqhost ? get_option_required("host") : get_option("host");
	if (p)
		mdu_appendf(query, sizeof(query), "hostname=%s&", p);

	/* +opt */
	if (((p = get_option("mx")) != NULL) && (*p))
		mdu_appendf(query, sizeof(query), "mx=%s&backmx=%s&", p, (get_option_onoff("backmx", 0)) ? "YES" : "NO");

	/* +opt */
	if (addr_af == AF_INET)
		append_addr4_option(query, sizeof(query), "myip=%s&");
	else
		append_addr_option(query, sizeof(query), "myip=%s&");

	if (get_option_onoff("wildcard", 0))
		mdu_appendf(query, sizeof(query), "wildcard=ON");

	trimamp(query);

	saved_http_af = mdu_http_force_af;
	if (addr_af)
		mdu_http_force_af = addr_af;

	r = http_req(ssl, 0, server ? server : get_option_required("server"), query, NULL, 1, &body);

	mdu_http_force_af = saved_http_af;
	switch (r) {
	case 200:
		if ((strstr(body, "dnserr")) || (strstr(body, "911"))) {
			error_exitcode = 2;
			error(M_DOWN);
		}

		if ((strstr(body, "badsys")) || (strstr(body, "numhost")) || (strstr(body, "ILLEGAL")))
			error(M_INVALID_PARAM__D, -1);

		if (strstr(body, "badagent"))
			error(M_INVALID_PARAM__D, -2);

		if ((strstr(body, "badauth")) || (strstr(body, "NOACCESS")) || (strstr(body, "!donator")))
			error(M_INVALID_AUTH);

		if ((strstr(body, "notfqdn")) || (strstr(body, "!yours")) || strstr(body, "nohost") || (strstr(body, "abuse")) || strstr(body, "NOSERVICE"))
			error(M_INVALID_HOST);

		if (strstr(body, "TOOSOON"))
			error(M_TOOSOON);

		if ((strstr(body, "nochg")) || (strstr(body, "good")) || (strstr(body, "NOERROR"))) {
			success();
			return;
		}

		error(M_UNKNOWN_RESPONSE__D, -1);
		break;
	case 401:
	case 403:
		error(M_INVALID_AUTH);
		break;
	}
	error(M_UNKNOWN_ERROR__D, r);
}

/*
	namecheap.com
	http://namecheap.simplekb.com/kb.aspx?show=article&articleid=27&categoryid=22

	---

http://dynamicdns.park-your-domain.com/update?host=host_name&domain=domain.com&password=domain_password[&ip=your_ip]

good:
"HTTP/1.1 200 OK
...

<?xml version="1.0"?>
<interface-response>
<IP>12.123.123.12</IP>
<Command>SETDNSHOST</Command>
<Language>eng</Language>
<ErrCount>0</ErrCount>
<ResponseCount>0</ResponseCount>
<MinPeriod>1</MinPeriod>
<MaxPeriod>10</MaxPeriod>
<Server>Reseller9</Server>
<Site>Namecheap</Site>
<IsLockable>True</IsLockable>
<IsRealTimeTLD>True</IsRealTimeTLD>
<TimeDifference>+03.00</TimeDifference>
<ExecTime>0.0625</ExecTime>
<Done>true</Done>
<debug><![CDATA[]]></debug>
</interface-response>"


bad:
"HTTP/1.1 200 OK
...

<?xml version="1.0"?>
<interface-response>
<Command>SETDNSHOST</Command>
<Language>eng</Language>
<ErrCount>1</ErrCount>
<errors>
<Err1>Passwords do not match</Err1>
</errors>
<ResponseCount>1</ResponseCount>
<responses>
<response>
<ResponseNumber>304156</ResponseNumber>
<ResponseString>Validation error; invalid ; password</ResponseString>
</response>
</responses>
<MinPeriod>1</MinPeriod>
<MaxPeriod>10</MaxPeriod>
<Server>Reseller1</Server>
<Site></Site>
<IsLockable>True</IsLockable>
<IsRealTimeTLD>True</IsRealTimeTLD>
<TimeDifference>+03.00</TimeDifference>
8<ExecTime>0.0625</ExecTime>
<Done>true</Done>
<debug><![CDATA[]]></debug>
</interface-response>"
*/
static void update_namecheap(const unsigned int ssl)
{
	long r;
	char *p;
	char *q;
	char *body;
	char query[2048];

	/* +opt +opt +opt */
	query[0] = '\0';
	mdu_appendf(query, sizeof(query), "/update?host=%s&domain=%s&password=%s", get_option_required("host"), get_option("user") ? : get_option_required("domain"), get_option_required("pass"));

	/* +opt */
	append_addr_option(query, sizeof(query), "&ip=%s");

	r = http_req(ssl, 0, "dynamicdns.park-your-domain.com", query, NULL, 0, &body);
	if (r == 200) {
		if (strstr(body, "<ErrCount>0<"))
			success();

		if ((p = strstr(body, "<Err1>")) != NULL) {
			p += 6;
			if ((q = strstr(p, "</")) != NULL) {
				*q = 0;
				if ((q - p) >= 64)
					p[64] = 0;

				error("%s", p);
			}
		}
		error(M_UNKNOWN_RESPONSE__D, -1);
	}

	error(M_UNKNOWN_ERROR__D, r);
}

/*
	eNom
	http://www.enom.com/help/faq_dynamicdns.asp

	---

good:
;URL Interface<br>
;Machine is Reseller5<br>
IP=127.0.0.1
Command=SETDNSHOST
Language=eng

ErrCount=0
ResponseCount=0
MinPeriod=1
MaxPeriod=10
Server=Reseller5
Site=eNom
IsLockable=True
IsRealTimeTLD=True
TimeDifference=+08.00
ExecTime=0.500

bad:
;URL Interface<br>
;Machine is Reseller4<br>
-Command=SETDNSHOST
Language=eng
ErrCount=1
Err1=Passwords do not match
ResponseCount=1
ResponseNumber1=304156
ResponseString1=Validation error; invalid ; password
MinPeriod=1
MaxPeriod=10
Server=Reseller4
Site=
IsLockable=True
IsRealTimeTLD=True
TimeDifference=+08.00
ExecTime=0.235
Done=true
*/
static void update_enom(const unsigned int ssl)
{
	long r;
	char *p;
	char *q;
	char *body;
	char query[2048];

	/* http://dynamic.name-services.com/interface.asp?Command=SetDNSHost&HostName=test&Zone=test.com&Address=1.2.3.4&DomainPassword=password */

	/* +opt +opt +opt */
	query[0] = '\0';
	mdu_appendf(query, sizeof(query), "/interface.asp?Command=SetDNSHost&HostName=%s&Zone=%s&DomainPassword=%s", get_option_required("host"), get_option("user") ? : get_option_required("domain"), get_option_required("pass"));

	/* +opt */
	append_addr_option(query, sizeof(query), "&Address=%s");

	r = http_req(ssl, 0, "dynamic.name-services.com", query, NULL, 0, &body);
	if (r == 200) {
		if (strstr(body, "ErrCount=0"))
			success();

		if ((p = strstr(body, "Err1=")) != NULL) {
			p += 5;
			if ((q = strchr(p, '\n')) != NULL) {
				*q = 0;
				if ((q - p) >= 64)
					p[64] = 0;
				if ((q = strchr(p, '\r')) != NULL)
					*q = 0;

				error("%s", p);
			}
		}
		error(M_UNKNOWN_RESPONSE__D, -1);
	}

	error(M_UNKNOWN_ERROR__D, r);
}

/*
	dnsExit
	https://api.dnsexit.com/dns/ud/?apikey=API-Key
	POST body: host=hostname[,hostname2][&ip=address]

	---

	{"code" : 0, "message" : "Success - some details about the update"}
	code:0 indicates successful updates.
	code:1 indicates IP address not changed.
	Other returning codes indicate errors.
*/
static void update_dnsexit(const unsigned int ssl)
{
	const char *p;
	long r;
	char *body;
	char query[512];
	char data[2048];
	int code;

	query[0] = '\0';
	mdu_appendf(query, sizeof(query), "/dns/ud/?apikey=%s", get_option_required("pass"));

	data[0] = '\0';
	mdu_appendf(data, sizeof(data), "host=%s", get_option_required("host"));
	append_addr_option(data, sizeof(data), "&ip=%s");

	r = _http_req(ssl, 1, "api.dnsexit.com", "POST", query, NULL, 0, data, &body);
	if (r == 200) {
		code = -1;
		if (((p = strstr(body, "\"code\"")) != NULL) && ((p = strchr(p, ':')) != NULL)) {
			while (isspace((unsigned char)*++p));

			if (isdigit((unsigned char)*p))
				code = atoi(p);
		}

		if (code == 0)
			success();

		if (code == 1)
			success_msg(M_SAME_RECORD, 1);

		error(M_UNKNOWN_RESPONSE__D, -1);
	}

	if (r == 401 || r == 403)
		error(M_INVALID_AUTH);

	error(M_UNKNOWN_ERROR__D, r);
}

/*
	ZoneEdit
	http://www.zoneedit.com/doc/dynamic.html

	---

"HTTP/1.1 200 OK
...
<SUCCESS CODE="200" TEXT="Update succeeded." ZONE="test123.com" HOST="www.test123.com" IP="1.2.3.4">"

"<ERROR CODE="707" TEXT="Duplicate updates for the same host/ip, adjust client settings" ZONE="testexamplesite4321.com" HOST="test.testexamplesite4321.com">"

"HTTP/1.1 401 Authorization Required
...
<title>Authentication Failed </title>"

ERROR CODE="[701-799]" TEXT="Description of the error" ZONE="Zone that Failed"
ERROR CODE="702" TEXT="Update failed." ZONE="%zone%"
ERROR CODE="703" TEXT="one of either parameters 'zones' or 'host' are required."
ERROR CODE="705" TEXT="Zone cannot be empty" ZONE="%zone%"
ERROR CODE="707" TEXT="Duplicate updates for the same host/ip, adjust client settings" ZONE="%zone%"
ERROR CODE="707" TEXT="Too frequent updates for the same host, adjust client settings" ZONE="%zone%"
ERROR CODE="704" TEXT="Zone must be a valid 'dotted' internet name." ZONE="%zone%"
ERROR CODE="701" TEXT="Zone is not set up in this account." ZONE="%zone%"
ERROR CODE="708" TEXT="Login/authorization error"
SUCCESS CODE="[200-201]" TEXT="Description of the success" ZONE="Zone that Succeeded"
SUCCESS CODE="200" TEXT="Update succeeded." ZONE="%zone%" IP="%dnsto%"
SUCCESS CODE="201" TEXT="No records need updating." ZONE="%zone%"
*/
static void update_zoneedit(const unsigned int ssl)
{
	long r;
	char *body;
	char *c;
	char query[2048];

	/* +opt */
	query[0] = '\0';
	mdu_appendf(query, sizeof(query), "/auth/dynamic.html?host=%s", get_option_required("host"));

	/* +opt */
	append_addr_option(query, sizeof(query), "&dnsto=%s");

	r = http_req(ssl, 0, "dynamic.zoneedit.com", query, NULL, 1, &body);
	switch (r) {
	case 200:
		if (strstr(body, "<SUCCESS CODE"))
			success();

		if ((c = strstr(body, "<ERROR CODE=\"")) != NULL) {
			r = atoi(c + 13);
			switch (r) {
			case 701: /* invalid "zone" */
				error(M_INVALID_HOST);
				break;
			case 702:
				error(M_TOOSOON);
				break;
			case 707: /* update is the same ip address? / too frequent updates */
				if (strstr(c, "Duplicate"))
					success();
				else
					error(M_TOOSOON);
				break;
			case 708: /* authorization error */
				error(M_INVALID_AUTH);
				break;
			case 709:
				error(M_INVALID_HOST);
				break;
			}
			error(M_UNKNOWN_RESPONSE__D, r);
		}
		error(M_UNKNOWN_RESPONSE__D, -1);
		break;
	case 401:
		error(M_INVALID_AUTH);
		break;
	}

	error(M_UNKNOWN_ERROR__D, r);
}

/*
	FreeDNS.afraid.org

	---

https://freedns.afraid.org/dynamic/update.php?XXXXXXXXXXYYYYYYYYYYYZZZZZZZ1111222&address=127.0.0.1

good:
	+"Updated foobar.mooo.com to 127.0.0.1 in 0.326 seconds"
	-"ERROR: Address 127.0.0.1 has not changed."
bad:
	-"ERROR: "800.0.0.1" is an invalid IP address."
	-"ERROR: Unable to locate this record (changed password recently? deleted and re-created this dns entry?)"
	-"ERROR: Invalid update URL (2)"
*/
static void update_afraid(const unsigned int ssl)
{
	long r;
	char *body;
	char query[2048];

	/* +opt */
	query[0] = '\0';
	mdu_appendf(query, sizeof(query), "/dynamic/update.php?%s", get_option_required("ahash"));

	/* +opt */
	append_addr_option(query, sizeof(query), "&address=%s");

	r = http_req(ssl, 0, "freedns.afraid.org", query, NULL, 0, &body);
	if (r == 200) {
		if ((strstr(body, "Updated")) && (strstr(body, "seconds")))
			success();
		else if ((strstr(body, "ERROR")) || (strstr(body, "fail"))) {
			if (strstr(body, "has not changed"))
				success_msg(M_SAME_RECORD, 1); /* update cookie */

			error(M_INVALID_AUTH);
		}
		else
			error(M_UNKNOWN_RESPONSE__D, -1);
	}

	error(M_UNKNOWN_ERROR__D, r);
}

/*
	cloudflare.com
	https://api.cloudflare.com/#dns-records-for-a-zone-update-dns-record

	---

PUT https://api.cloudflare.com/client/v4/zones/zone_id/dns_records/record_id
Headers: Authorization: Bearer API-token
         Content-Type: application/json
Data:    {"type":"A","name":"e.example.com","content":"198.51.100.4","proxied":false}

good:
"HTTP/1.1 200 OK
 {
  "success": true,
  "errors": [],
  "messages": [],
  "result": {
    "id": "372e67954025e0ba6aaa6d586b9e0b59",
    "type": "A",
    "name": "e.example.com",
    "content": "198.51.100.4",
    "proxiable": true,
    "proxied": false,
    "ttl": {},
    "locked": false,
    "zone_id": "023e105f4ecef8ad9ca31a8372d0c353",
    "zone_name": "example.com",
    "created_on": "2014-01-01T05:20:00.12345Z",
    "modified_on": "2014-01-01T05:20:00.12345Z",
    "data": {}
  }
}"

bad: HTTP non-200 response and JSON response has 'success:"false"'; 400 and 403
     mean bad or invalid auth and JSON response will include "code:6003" for 400
     and "code:9103" for 403
     HTTP 200 response but JSON response has "total_count:0", which means the
     search for the given hostname produced no results


records can be created via a POST request to the same URL, minus the record_id:
PUT https://api.cloudflare.com/client/v4/zones/zone_id/dns_records
and relevant reponses are similar.

record_id can be retrieved via
GET https://api.cloudflare.com/client/v4/zones/zone_id/dns_records?type=A&name=e.example.com
good:
"{
  "success": true,
  "errors": [],
  "messages": [],
  "result": [
    {
      "id": "372e67954025e0ba6aaa6d586b9e0b59",
      "type": "A",
      "name": "e.example.com",
      "content": "198.51.100.4",
      "proxiable": true,
      "proxied": false,
      "ttl": {},
      "locked": false,
      "zone_id": "zone_id",
      "zone_name": "example.com",
      "created_on": "2014-01-01T05:20:00.12345Z",
      "modified_on": "2014-01-01T05:20:00.12345Z",
      "data": {}
    }
  ]
}"

zone_id can be retrieved via
GET https://api.cloudflare.com/client/v4/zones?name=example.com&status=active
but this is unimplemented here.
*/
static char *remove_spaces(const char *body)
{
	int i, length = 0, j = 0;
	char *copy;

	/* first, count how many non-space characters there are */
	for (i = 0; body[i] != '\0'; i++) {
		if (body[i] != ' ')
			length++;
	}

	/* allocate memory for the new string (plus null terminator) */
	copy = (char *)malloc(length + 1);
	if (!copy)
		error(M_ERROR_MEM_ALLOC);

	/* copy non-space characters to the new string */
	for (i = 0; body[i] != '\0'; i++) {
		if (body[i] != ' ')
			copy[j++] = body[i];
	}
	copy[j] = '\0'; /* null-terminate the new string */

	return copy;
}

static int cloudflare_errorcheck(const int code, const char *req, char *body)
{
	if (code == 200) {
		if (strstr(body, "\"success\":true") != NULL) {
			if (strstr(body, "\"total_count\":0") != NULL)
				return 1;

			return 0;
		}
		else {
			free(body);
			error(M_UNKNOWN_RESPONSE__D, -1);
		}
	}
	else if (code == 400 && strstr(body, "\"code\":6003") != NULL) {
		free(body);
		error(M_INVALID_AUTH);
	}
	else if (code == 403 && strstr(body, "\"code\":9103") != NULL) {
		free(body);
		error(M_INVALID_AUTH);
	}
	else if (code == 403 && strstr(body, "\"code\":10000") != NULL) {
		free(body);
		error(M_INVALID_AUTH);
	}

	free(body);
	error("%s returned HTTP error code %d.", req, code);

	return -1;
}

static const char *cloudflare_record_type(const char *addr)
{
	switch (mdu_addr_family(addr, NULL, 0)) {
	case AF_INET:
		return "A";
#ifdef TCONFIG_IPV6
	case AF_INET6:
		return "AAAA";
#endif
	}

	return NULL;
}

static int cloudflare_content_matches(const char *content, const char *addr)
{
	const char *quote;
	size_t len;

	quote = strchr(content, '"');
	if (quote == NULL)
		return 0;

	len = quote - content;
	return (strlen(addr) == len) && (strncmp(addr, content, len) == 0);
}

/* warning! doesn't work (in libcurl version) with dump enabled! */
static void update_cloudflare(const unsigned int ssl)
{
	char header[HALF_BLOB];
	const char *zone;
	const char *host;
	char query[QUARTER_BLOB];
	char *body = NULL;
	char *body_copy = NULL;
	long s;
	const char *addr;
	const char *record_type;
	int prox, r, current_proxied;
	char *find;
	char *found;
	char data[QUARTER_BLOB];

	/* +opt */
	header[0] = '\0';
	mdu_appendf(header, HALF_BLOB, "User-Agent: " AGENT "\r\nAuthorization: Bearer %s\r\nContent-Type: application/json\r\nCache-Control: no-cache", get_option_required("pass"));

	zone = get_option_required("url");
	host = get_option_required("host");
	addr = get_address(1);
	prox = get_option_onoff("wildcard", 0);
	record_type = cloudflare_record_type(addr);
	if (record_type == NULL)
		error(M_INVALID_PARAM__S, "addr");

	/* +opt +opt */
	query[0] = '\0';
	mdu_appendf(query, QUARTER_BLOB, "/client/v4/zones/%s/dns_records?type=%s&name=%s&order=name&direction=asc", zone, record_type, host);

	s = http_req(ssl, 1, "api.cloudflare.com", query, header, 0, &body);

	if (s == -1)
		error(M_ERROR_GET_IP);
	else if (s == -2)
		error(M_ERROR_MEM_STREAM);

	body_copy = remove_spaces(body);
	if (!body_copy)
		error(M_ERROR_MEM_ALLOC);

	r = cloudflare_errorcheck(s, "GET", body_copy);

	if (r == 1) { /* no existing record - create with POST */
		if (get_option_onoff("backmx", 0)) {
			query[0] = '\0';
			mdu_appendf(query, QUARTER_BLOB, "/client/v4/zones/%s/dns_records", zone);
			/* continue to PUT/POST logic below */
		}
		else {
			free(body_copy);
			error(M_INVALID_HOST);
		}
	}
	else if (r == 0) { /* record exists */
		/* check if IP actually changed */
		find = "\"content\":\"";
		if ((found = strstr(body_copy, find)) == NULL) {
			free(body_copy);
			error(M_UNKNOWN_RESPONSE__D, -1);
		}

		found += strlen(find);
		if (cloudflare_content_matches(found, addr)) {
			/* IP is the same - check proxied flag consistency */
			current_proxied = (strstr(body_copy, "\"proxied\":true") != NULL);
			if ((prox && current_proxied) || (!prox && !current_proxied)) {
				free(body_copy);
				success_msg(M_SAME_RECORD, 1); /* update cookie and exit */
			}
			/* if proxied flag differs, we still need to update */
		}

		/* extract record ID */
		find = "\"id\":\"";
		if ((found = strstr(body_copy, find)) == NULL) {
			free(body_copy);
			error(M_UNKNOWN_RESPONSE__D, -1);
		}

		found += strlen(find);
		{
			char *quote = strchr(found, '"');
			if (quote == NULL) {
				free(body_copy);
				error(M_UNKNOWN_RESPONSE__D, -1);
			}
			*quote = '\0'; /* truncate at closing quote */
		}

		query[0] = '\0';
		mdu_appendf(query, QUARTER_BLOB, "/client/v4/zones/%s/dns_records/%s", zone, found);
	}
	else {
		/* r == -1 - error already handled inside cloudflare_errorcheck */
		free(body_copy);
		error(M_UNKNOWN_ERROR__D, r);
	}

	free(body_copy);
	body_copy = NULL;

	/* prepare JSON payload */
	data[0] = '\0';
	mdu_appendf(data, QUARTER_BLOB, "{\"content\":\"%s\",\"name\":\"%s\",\"proxied\":%s,\"type\":\"%s\"}", addr, host, (prox ? "true" : "false"), record_type);

	/* POST for create, PUT for update */
	s = _http_req(ssl, 1, "api.cloudflare.com", (r == 1) ? "POST" : "PUT", query, header, 0, data, &body);

	if (s == -1)
		error(M_ERROR_GET_IP);
	else if (s == -2)
		error(M_ERROR_MEM_STREAM);

	body_copy = remove_spaces(body);
	if (!body_copy)
		error(M_ERROR_MEM_ALLOC);

	r = cloudflare_errorcheck(s, (r == 1) ? "POST" : "PUT", body_copy);

	free(body_copy); /* always free before exit */

	if (r != 0)
		error(M_UNKNOWN_ERROR__D, r);

	success();
}

/* duckdns.org
 * https://www.duckdns.org/install.jsp
 */
static void update_duckdns(const unsigned int ssl)
{
	long r;
	char *body;
	char query[2048];

	query[0] = '\0';
	mdu_appendf(query, sizeof(query), "/update?domains=%s&token=%s", get_option_required("host"), get_option_required("ahash"));

	append_addr_option(query, sizeof(query), "&ip=%s");

	r = http_req(ssl, 0, "www.duckdns.org", query, NULL, 0, &body);
	if (r == 200) {
		if (strstr(body, "OK"))
			success();

		error(M_UNKNOWN_RESPONSE__D, -1);
	}

	error(M_UNKNOWN_ERROR__D, r);
}

/* wget/custom */
static void update_custom(void)
{
	long r;
	char *c;
	char url[256];
	int https;
	char *host;
	char path[256];
	char *p;
	char *body;
#ifdef TCONFIG_IPV6
	const char *addr6;
#endif /* TCONFIG_IPV6 */

	/*
	 * Custom URL format:
	 *   http[s]://domain[:port]/path?query
	 *
	 * URL userinfo (user:pass@) is not parsed here. If present, it is
	 * only used as an authentication marker; http_req() still reads the
	 * Basic authentication credentials from the user/pass options.
	 */

	if (strlcpy(url, get_option_required("url"), sizeof(url)) >= sizeof(url))
		error(M_INVALID_PARAM__S, "url");

	https = 0;
	host = url + 7;
	if (strncasecmp(url, "https://", 8) == 0) {
		https = 1;
		++host;
	}
	else if (strncasecmp(url, "http://", 7) != 0)
		error(M_INVALID_PARAM__S, "url");

	if ((p = strchr(host, '/')) == NULL)
		error(M_INVALID_PARAM__S, "url");

	if (strlcpy(path, p, sizeof(path)) >= sizeof(path))
		error(M_INVALID_PARAM__S, "url");

	*p = 0;

	if ((c = strstr(path, "@IP6")) != NULL) {
#ifdef TCONFIG_IPV6
		addr6 = get_address6();
		replace_path_token(path, sizeof(path), c, 4, addr6);
#else
		error("IPv6 support not compiled in.");
#endif /* TCONFIG_IPV6 */
	}
	else if ((c = strstr(path, "@IP")) != NULL)
		replace_path_token(path, sizeof(path), c, 3, get_address(1));

	logmsg(LOG_DEBUG, "*** %s: host: %s, path: %s", __FUNCTION__, host, path);

	if ((c = strrchr(host, '@')) != NULL) {
		*c = 0;
		host = c + 1;
		r = http_req(https, 1, host, path, NULL, 1, &body);
	}
	else
		r = http_req(https, 1, host, path, NULL, 0, &body);

	logmsg(LOG_DEBUG, "*** %s: IP: %s HOST: %s", __FUNCTION__, body, host);

	switch (r) {
	case 200:
	case 302: /* redirect -- assume ok */
		success();
		break;
	case 401:
		error(M_INVALID_AUTH);
		break;
	}

	error(M_UNKNOWN_ERROR__D, r);
}

static void check_cookie(void)
{
	const char *c;
	char addr[INET6_ADDRSTRLEN];
	long tm;

	logmsg(LOG_DEBUG, "*** %s: IN", __FUNCTION__);

	mdu_addr_cache_cold = 0;

	if (((c = get_option("cookie")) == NULL) || (!read_tmaddr(c, &tm, addr, sizeof(addr)))) {
		logmsg(LOG_DEBUG, "*** %s: no cookie", __FUNCTION__);
		return;
	}

	if ((c = get_update_address(0)) == NULL) {
		logmsg(LOG_DEBUG, "*** %s: no address specified", __FUNCTION__);
		return;
	}
	if (mdu_addr_cache_cold) {
		logmsg(LOG_DEBUG, "*** %s: cold external checker cache, ignoring cookie", __FUNCTION__);
		return;
	}
	if (strcmp(c, addr) != 0) {
		logmsg(LOG_DEBUG, "*** %s: address is different (%s != %s)", __FUNCTION__, c, addr);
		return;
	}

	logmsg(LOG_DEBUG, "*** %s: %s (%s)", __FUNCTION__, M_SAME_IP, c);
	puts(M_SAME_IP);
	save_msg(M_SAME_IP);

	logmsg(LOG_DEBUG, "*** %s: EXIT", __FUNCTION__);

	exit(3);
}

static void save_cookie(void)
{
	const char *cookie;
	const char *c;
	long now;
	char s[256];

	now = time(NULL);
	if (now < Y2K) {
		logmsg(LOG_DEBUG, "*** %s: no time", __FUNCTION__);
		return;
	}

	if ((cookie = get_option("cookie")) == NULL) {
		logmsg(LOG_DEBUG, "*** %s: no cookie", __FUNCTION__);
		return;
	}

	if ((c = get_update_address(0)) == NULL) {
		logmsg(LOG_DEBUG, "*** %s: no address specified", __FUNCTION__);
		return;
	}

	snprintf(s, sizeof(s), "%ld,%s", now, c);
	f_write_string(cookie, s, FW_NEWLINE, 0);

	logmsg(LOG_DEBUG, "*** %s: OUT cookie=[%s]", __FUNCTION__, s);
}

int main(int argc, char *argv[])
{
	const char *p, *c, *fo;
	unsigned int mwan_num, wan_unit;

	g_argc = argc;
	g_argv = argv;

	printf("mdu v" VERSION
#ifdef USE_LIBCURL
	" [libcurl]\n\n"
#else
	" [sockets]\n\n"
#endif
	"Copyright (C) 2007-2009 Jonathan Zarate\n"
	"Fixes/updates (C) 2018 - 2025 pedro\n\n");

	openlog("mdu", LOG_PID, LOG_DAEMON);

#ifdef USE_LIBCURL
	logmsg(LOG_DEBUG, "*** %s: IN v" VERSION " [libcurl]", __FUNCTION__);
#else
	logmsg(LOG_DEBUG, "*** %s: IN v" VERSION " [sockets]", __FUNCTION__);
#endif

	/* global variable */
	if ((blob = malloc(BLOB_SIZE)) == NULL) {
		logmsg(LOG_ERR, "Cannot alocate memory, aborting ...");
		return 1;
	}
	blob[0] = '\0';

	mkdir("/var/lib/mdu", 0700);
	chdir("/var/lib/mdu");
	eval("rm", "-f", MDU_STOP_FN); /* remove stop file on start */


	/* Bind failover requests and external checkers to the selected WAN */
	fo = get_option("failover");
	c = get_option("addr");
	mdu_failover = (fo != NULL);
	if (mdu_failover || (c && *c == '@')) {
		mwan_num = mwan_active_num();
		wan_unit = mdu_failover ? atoi(fo) : (c[1] ? atoi(c + 1) : 1);
		if ((mdu_failover || mwan_num) && (wan_unit < 1 || wan_unit > mwan_num))
			error(M_INVALID_PARAM__S, mdu_failover ? "failover" : "addr");
		if (mdu_failover || mwan_num > 1) {
			get_wan_prefix(wan_unit, sPrefix, sizeof(sPrefix));
			snprintf(ifname, sizeof(ifname), "%s", get_wanface(sPrefix));
			if (!ifname[0] || !strcmp(ifname, "none") || get_wanx_proto(sPrefix) == WP_DISABLED || (mdu_failover && !check_wanup(sPrefix)))
				error(M_ERROR_GET_IP);
		}
		if (mwan_num == 0) {
			logmsg(LOG_DEBUG, "*** %s: checking for no WAN mode - true, using custom interface: %s", __FUNCTION__, nvram_safe_get("ddnsx_custom_if"));
			snprintf(ifname, sizeof(ifname), "%s", nvram_safe_get("ddnsx_custom_if"));
		}
		else
			logmsg(LOG_DEBUG, "*** %s: checking for no WAN mode - false, using default interface: %s", __FUNCTION__, ifname[0] != '\0' ? ifname : get_wanface("wan"));
	}

	check_cookie();

	p = get_option_required("service");

	logmsg(LOG_DEBUG, "*** %s: proceeding DDNS server update [service: %s ] ...", __FUNCTION__, p);

	if (strcmp(p, "changeip") == 0)
		update_dua("dyndns", 1, "nic.changeip.com", "/nic/update", 1, 0);
	else if (strcmp(p, "cloudflare") == 0)
		update_cloudflare(1);
	else if (strcmp(p, "dnsexit") == 0)
		update_dnsexit(1);
	else if (strcmp(p, "dnshenet") == 0)
		update_dua(NULL, 1, "dyn.dns.he.net", "/nic/update", 0, 0);
	else if (strcmp(p, "dnsomatic") == 0)
		update_dua(NULL, 1, "updates.dnsomatic.com", "/nic/update", 0, 0);
	else if (strcmp(p, "dyndns") == 0)
		update_dua("dyndns", 1, "members.dyndns.org", "/nic/update", 1, 0);
	else if (strcmp(p, "dyndns-static") == 0)
		update_dua("statdns", 1, "members.dyndns.org", "/nic/update", 1, 0);
	else if (strcmp(p, "dyndns-custom") == 0)
		update_dua("custom", 1, "members.dyndns.org", "/nic/update", 1, 0);
	else if (strcmp(p, "easydns") == 0)
		update_dua(NULL, 1, "members.easydns.com", "/dyn/dyndns.php", 1, 0);
	else if (strcmp(p, "enom") == 0)
		update_enom(1); /* fixed cert */
	else if (strcmp(p, "afraid") == 0)
		update_afraid(1);
	else if (strcmp(p, "heipv6tb") == 0)
		update_dua("heipv6tb", 1, "ipv4.tunnelbroker.net", "/nic/update", 1, AF_INET);
	else if (strcmp(p, "namecheap") == 0)
		update_namecheap(1);
	else if (strcmp(p, "noip") == 0)
		update_dua(NULL, 1, "dynupdate.no-ip.com", "/nic/update", 1, 0);
	else if (strcmp(p, "opendns") == 0)
		update_dua(NULL, 1, "updates.opendns.com", "/nic/update", 0, 0);
	else if (strcmp(p, "ovh") == 0)
		update_dua("dyndns", 1, "www.ovh.com", "/nic/update", 1, 0);
	else if (strcmp(p, "pairdomains") == 0)
		update_dua(NULL, 1, "dynamic.pairdomains.com", "/nic/update", 1, 0);
	else if (strcmp(p, "pubyun") == 0)
		update_dua(NULL, 0, "members.3322.org", "/dyndns/update", 1, 0); /* bad cert */
	else if (strcmp(p, "pubyun-static") == 0)
		update_dua("statdns", 0, "members.3322.org", "/dyndns/update", 1, 0); /* bad cert */
	else if (strcmp(p, "zoneedit") == 0)
		update_zoneedit(1);
	else if (strcmp(p,  "duckdns") ==0)
		update_duckdns(1);
	else if ((strcmp(p, "wget") == 0) || (strcmp(p, "custom") == 0))
		update_custom();
	else
		error("Unknown service");

	logmsg(LOG_DEBUG, "*** %s: OUT", __FUNCTION__);

	return 1;
}
