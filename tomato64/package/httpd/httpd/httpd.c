/*
 *
 * micro_httpd/mini_httpd
 *
 * Copyright © 1999,2000 by Jef Poskanzer <jef@acme.com>.
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE AUTHOR OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 *
 */
/*
 *
 * Copyright 2003, CyberTAN  Inc.  All Rights Reserved
 *
 * This is UNPUBLISHED PROPRIETARY SOURCE CODE of CyberTAN Inc.
 * the contents of this file may not be disclosed to third parties,
 * copied or duplicated in any form without the prior written
 * permission of CyberTAN Inc.
 *
 * This software should be used as a reference only, and it not
 * intended for production use!
 *
 * THIS SOFTWARE IS OFFERED "AS IS", AND CYBERTAN GRANTS NO WARRANTIES OF ANY
 * KIND, EXPRESS OR IMPLIED, BY STATUTE, COMMUNICATION OR OTHERWISE.  CYBERTAN
 * SPECIFICALLY DISCLAIMS ANY IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS
 * FOR A SPECIFIC PURPOSE OR NONINFRINGEMENT CONCERNING THIS SOFTWARE
 *
 */
/*
 *
 * Modified for Tomato Firmware
 * Portions, Copyright (C) 2006-2009 Jonathan Zarate
 *
 * Fixes/updates (C) 2018 - 2026 pedro
 * https://freshtomato.org/
 *
 */


#ifdef TTYD_PROXY
#define _GNU_SOURCE
#endif /* TTYD_PROXY */
#include <errno.h>
#include <fcntl.h>
#include <time.h>
#include <netinet/in.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <getopt.h>
#include <sys/wait.h>
#ifndef TOMATO64
#include <error.h>
#include <sys/signal.h>
#else
#include <signal.h>
#endif /* TOMATO64 */
#include <netinet/tcp.h>
#include <sys/stat.h>
#include <dirent.h>
#ifdef TOMATO64
#include <limits.h>
#endif /* TOMATO64 */
#ifdef TOMATO64_BE14000
#include <sys/un.h>
#endif /* TOMATO64_BE14000 */

#include <wlutils.h>
#include "tomato.h"
#ifdef TCONFIG_HTTPS
 #include "mssl.h"
  #ifdef USE_OPENSSL
   #include <openssl/opensslv.h>
    #ifdef TTYD_PROXY
     #include <openssl/ssl.h>
    #endif /* TTYD_PROXY */
  #endif
 #define HTTPS_CRT_VER		"1"
#endif
#include <sys/ioctl.h>
#ifndef TOMATO64
#include <linux/compiler.h>
#endif /* TOMATO64 */
#include <sys/sysmacros.h>
#include <mtd/mtd-user.h>

#ifndef TOMATO64
#define HTTP_MAX_LISTENERS	16
#else
#define HTTP_MAX_LISTENERS	((4 * BRIDGE_COUNT) + (2 * MWAN_MAX) + 4)
#endif /* TOMATO64 */
#define SERVER_NAME		"httpd"
#define PROTOCOL		"HTTP/1.0"
#define RFC1123FMT		"%a, %d %b %Y %H:%M:%S GMT"
#ifdef TCONFIG_BCMARM
 #define MAX_CONN_ACCEPT	128
#else
 #define MAX_CONN_ACCEPT	64
#endif
#define MAX_CONN_TIMEOUT	30
#define USER_DEFAULT		"root"
#define PASS_DEFAULT		"admin"

#define LOGIN_STAMP_DIR		"/tmp/httpd"
#define LOGIN_STAMP_NAME	"httpd-gui-login-"
#define LOGIN_STAMP_PREFIX	LOGIN_STAMP_DIR "/" LOGIN_STAMP_NAME
#define LOGIN_LOCK_PATH		LOGIN_STAMP_DIR "/httpd-gui-login.lock"
#define LOGIN_COOKIE_NAME	"tomato_gui_session"
#define LOGIN_COOKIE_LEN	16
#define LOGIN_MARKER_MAX_AGE	(24 * 60 * 60)

#define DO_FILE_MAX_BYTES	(10UL * 1024UL * 1024UL)
#define CFE_MTD_PATH		"/dev/mtd0ro"
#define MTD_CHAR_MAJOR		90
#define CFE_MTD0RO_MINOR	1

/* needed by logmsg() */
#define LOGMSG_DISABLE		0
#define LOGMSG_NVDEBUG		"httpd_debug"


struct sockaddr_storage clientsai;
FILE *connfp = NULL;
int do_ssl;
int post;
int header_sent;
int connfd = -1;

const char mime_html[] = "text/html; charset=utf-8";
const char mime_plain[] = "text/plain";
const char mime_javascript[] = "text/javascript";
const char mime_binary[] = "application/tomato-binary-file"; /* instead of "application/octet-stream" to make browser just "save as" and prevent automatic detection weirdness */
const char mime_octetstream[] = "application/octet-stream";

typedef struct {
	int count;
	fd_set lfdset;
	struct {
		int listenfd;
		unsigned short ssl;
		unsigned short port;
	} listener[HTTP_MAX_LISTENERS];
} listeners_t;

typedef enum {
	AUTH_NONE,
	AUTH_OK,
	AUTH_BAD
} auth_t;

char authinfo[512];
#ifdef TCONFIG_IPV6
char client_addr[INET6_ADDRSTRLEN];
#else
char client_addr[INET_ADDRSTRLEN];
#endif

static char login_cookie[LOGIN_COOKIE_LEN + 1];
static char login_cookie_header[192];
static unsigned long login_cookie_seq;

static listeners_t listeners;
static int disable_maxage = 0;
static int http_port;
static int maxfd = -1;
static const int int_1 = 1;
static const char pidfile[] = "/var/run/httpd.pid";

#ifdef TTYD_PROXY
#include <sys/un.h>
#include <poll.h>
#include "ttyd.h"
#endif /* TTYD_PROXY */

static const char *http_status_desc(int status)
{
	switch (status) {
	case 200:
		return "OK";
	case 302:
		return "Found";
	case 400:
		return "Invalid Request";
	case 401:
		return "Unauthorized";
	case 404:
		return "Not Found";
	case 501:
		return "Not Implemented";
#ifdef TOMATO64
	case 503:
		return "Service Unavailable";
#endif /* TOMATO64 */
	}
	return "Unknown";
}

void send_header(int status, const char* header, const char* mime, int cache)
{
	time_t now;
	char tms[128];

	now = time(NULL);
	if (now < Y2K)
		now += Y2K;

	strftime(tms, sizeof(tms), RFC1123FMT, gmtime(&now));
	web_printf("%s %d %s\r\n"
	           "Server: %s\r\n"
	           "Date: %s\r\n"
	           "X-Frame-Options: SAMEORIGIN\r\n",
	           PROTOCOL, status, http_status_desc(status),
	           SERVER_NAME,
	           tms);

	if (mime)
		web_printf("Content-Type: %s\r\n", mime);

	if (cache > 0 && !disable_maxage)
		web_printf("Cache-Control: max-age=%d\r\n", cache * 3600);
	else {
		web_puts("Cache-Control: no-cache, no-store, must-revalidate, private\r\n"
		         "Expires: Thu, 31 Dec 1970 00:00:00 GMT\r\n"
		         "Pragma: no-cache\r\n");
	}
	if (login_cookie_header[0] != '\0') {
		web_printf("%s\r\n", login_cookie_header);
		login_cookie_header[0] = '\0';
	}

	if (header)
		web_printf("%s\r\n", header);

	web_puts("Connection: close\r\n\r\n");

	header_sent = 1;
}

void send_error(int status, const char *header, const char *text)
{
	const char *s = http_status_desc(status);

	send_header(status, header, mime_html, 0);
	web_printf("<html>"
	           "<head><title>Error</title></head>"
	           "<body>"
	           "<h2>%d %s</h2> %s"
	           "</body></html>",
	           status, s, text ? text : s);
}

void redirect(const char *path)
{
	char s[512];

	snprintf(s, sizeof(s), "Location: %s", path);
	send_header(302, s, mime_html, 0);
	web_puts(s);

	logmsg(LOG_DEBUG, "*** %s: Redirect: %s", __FUNCTION__, path);
}

int skip_header(int *len)
{
	char buf[2048];
	int l;

	while (*len > 0) {
		if (!web_getline(buf, MIN((unsigned int) *len, sizeof(buf))))
			break;

		l = strlen(buf);
		if (l > *len)
			l = *len;

		*len -= l;
		if ((strcmp(buf, "\n") == 0) || (strcmp(buf, "\r\n") == 0))
			return 1;
	}

	return 0;
}

static void eat_garbage(void)
{
	int i;
	int flags;

	/* eat garbage \r\n (IE6, ...) or browser ends up with a tcp reset error message */
	if ((!do_ssl) && (post)) {
		if (((flags = fcntl(connfd, F_GETFL)) != -1) && (fcntl(connfd, F_SETFL, flags | O_NONBLOCK) != -1)) {
			for (i = 0; i < 1024; ++i) {
				if (fgetc(connfp) == EOF)
					break;
			}
			fcntl(connfd, F_SETFL, flags);
		}
	}
}

static void send_authenticate(void)
{
	char header[128];
	const char *realm;

	realm = nvram_get("router_name");
	if ((realm == NULL) || (*realm == 0) || (strlen(realm) > 64))
		realm = "unknown";

	memset(header, 0, sizeof(header));
	snprintf(header, sizeof(header), "WWW-Authenticate: Basic realm=\"%s\"", realm);
	send_error(401, header, NULL);
}

static void auth_fail(int clen)
{
	if (post)
		web_eat(clen);

	eat_garbage();
	send_authenticate();
}

static void get_client_addr(void)
{
	void *addr = NULL;

	if (clientsai.ss_family == AF_INET)
		addr = &(((struct sockaddr_in*) &clientsai)->sin_addr);
#ifdef TCONFIG_IPV6
	else if (clientsai.ss_family == AF_INET6)
		addr = &(((struct sockaddr_in6*) &clientsai)->sin6_addr);
#endif

	inet_ntop(clientsai.ss_family, addr, client_addr, sizeof(client_addr));
}


static unsigned long login_hash_add(unsigned long hash, const char *s)
{
	while ((s != NULL) && (*s != '\0')) {
		hash = ((hash << 5) + hash) ^ (unsigned char)*s;
		s++;
	}

	return hash;
}

static unsigned long login_identity_hash(void)
{
	unsigned long hash;
	char port[16];

	hash = 5381;
	hash = login_hash_add(hash, authinfo);
	hash = login_hash_add(hash, "|");
	hash = login_hash_add(hash, client_addr);
	hash = login_hash_add(hash, "|");

	memset(port, 0, sizeof(port));
	snprintf(port, sizeof(port), "%d:%d", http_port, do_ssl ? 1 : 0);
	hash = login_hash_add(hash, port);

	return hash;
}

static void login_session_path(char *path, size_t pathlen, const char *token)
{
	unsigned long hash;

	hash = login_identity_hash();
	hash = login_hash_add(hash, "|");
	hash = login_hash_add(hash, token);

	snprintf(path, pathlen, "%s%08lx", LOGIN_STAMP_PREFIX, hash);
}

static int login_cookie_char(char c)
{
	return (((c >= '0') && (c <= '9')) || ((c >= 'a') && (c <= 'f')));
}

static int login_cookie_value_ok(const char *s)
{
	int i;

	if (s == NULL)
		return 0;

	for (i = 0; i < LOGIN_COOKIE_LEN; i++) {
		if (!login_cookie_char(s[i]))
			return 0;
	}

	return (s[LOGIN_COOKIE_LEN] == '\0');
}

static void login_cookie_parse(const char *cookie)
{
	const char *p;
	int name_len;
	int i;

	if ((cookie == NULL) || (login_cookie[0] != '\0'))
		return;

	name_len = strlen(LOGIN_COOKIE_NAME);
	p = cookie;

	while (*p != '\0') {
		while ((*p == ' ') || (*p == '\t') || (*p == ';'))
			p++;

		if ((strncmp(p, LOGIN_COOKIE_NAME, name_len) == 0) && (p[name_len] == '=')) {
			p += name_len + 1;

			for (i = 0; (i < LOGIN_COOKIE_LEN) && login_cookie_char(p[i]); i++)
				login_cookie[i] = p[i];

			login_cookie[i] = '\0';

			if (i != LOGIN_COOKIE_LEN)
				login_cookie[0] = '\0';

			return;
		}

		while ((*p != '\0') && (*p != ';'))
			p++;
	}
}

static void login_cookie_set(const char *token)
{
	if ((token == NULL) || (!login_cookie_value_ok(token)))
		return;

	snprintf(login_cookie_header, sizeof(login_cookie_header),
	         "Set-Cookie: %s=%s; Path=/; HttpOnly; SameSite=Strict",
	         LOGIN_COOKIE_NAME, token);
}

static void login_cookie_expire(void)
{
	snprintf(login_cookie_header, sizeof(login_cookie_header),
	         "Set-Cookie: %s=; Path=/; Max-Age=0; Expires=Thu, 01 Jan 1970 00:00:00 GMT; HttpOnly; SameSite=Strict",
	         LOGIN_COOKIE_NAME);
}

static void login_new_token(char *token, size_t tokenlen)
{
	unsigned long h1;
	unsigned long h2;
	char tmp[64];

	login_cookie_seq++;

	memset(tmp, 0, sizeof(tmp));
	snprintf(tmp, sizeof(tmp), "%lu:%lu:%d:%lu",
	         (unsigned long)time(NULL),
	         login_cookie_seq,
	         getpid(),
	         (unsigned long)clock());

	h1 = login_identity_hash();
	h1 = login_hash_add(h1, "|");
	h1 = login_hash_add(h1, tmp);

	h2 = 2166136261UL;
	h2 = login_hash_add(h2, tmp);
	h2 = login_hash_add(h2, "|");
	h2 = login_hash_add(h2, authinfo);
	h2 = login_hash_add(h2, client_addr);

	snprintf(token, tokenlen, "%08lx%08lx", h1, h2);
	token[LOGIN_COOKIE_LEN] = '\0';
}

static int login_lock_acquire(void)
{
	struct flock fl;
	int fd;
	int r;

	fd = open(LOGIN_LOCK_PATH, O_RDWR | O_CREAT, 0600);
	if (fd < 0)
		return -1;

	memset(&fl, 0, sizeof(fl));
	fl.l_type = F_WRLCK;
	fl.l_whence = SEEK_SET;

	do {
		r = fcntl(fd, F_SETLKW, &fl);
	} while ((r < 0) && (errno == EINTR));

	if (r < 0) {
		close(fd);
		return -1;
	}

	return fd;
}

static void login_lock_release(int fd)
{
	struct flock fl;

	if (fd < 0)
		return;

	memset(&fl, 0, sizeof(fl));
	fl.l_type = F_UNLCK;
	fl.l_whence = SEEK_SET;
	fcntl(fd, F_SETLK, &fl);
	close(fd);
}

static int login_create_marker(const char *token)
{
	char path[96];
	int fd;

	if (!login_cookie_value_ok(token))
		return 0;

	login_session_path(path, sizeof(path), token);

	fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
	if (fd < 0)
		return 0;

	close(fd);
	return 1;
}

static int login_marker_valid(void)
{
	char path[96];
	struct stat st;

	if (!login_cookie_value_ok(login_cookie))
		return 0;

	login_session_path(path, sizeof(path), login_cookie);

	if (lstat(path, &st) != 0)
		return 0;

	if (!S_ISREG(st.st_mode))
		return 0;

	if ((st.st_mode & 0777) != 0600)
		return 0;

	return 1;
}

/*
 * Marker files only suppress duplicate "login successful" messages; they
 * are not an authorization boundary. Browser session cookies disappear
 * without an explicit GUI logout, so their zero-length marker files can
 * otherwise accumulate for the entire router uptime.
 *
 * Caller holds LOGIN_LOCK_PATH while this runs.
 */
static int login_marker_name_ok(const char *name)
{
	const char *p;
	size_t prefix_len;
	size_t hash_len;

	if (name == NULL)
		return 0;

	prefix_len = strlen(LOGIN_STAMP_NAME);
	if (strncmp(name, LOGIN_STAMP_NAME, prefix_len) != 0)
		return 0;

	p = name + prefix_len;
	hash_len = 0;
	while (login_cookie_char(p[hash_len]))
		hash_len++;

	if ((hash_len < 8) || (hash_len > (sizeof(unsigned long) * 2)))
		return 0;

	return (p[hash_len] == '\0');
}

static void login_marker_gc(void)
{
	DIR *dir;
	struct dirent *de;
	struct stat st;
	char path[96];
	time_t now;
	int n;

	now = time(NULL);
	if (now == (time_t)-1)
		return;

	dir = opendir(LOGIN_STAMP_DIR);
	if (dir == NULL)
		return;

	while ((de = readdir(dir)) != NULL) {
		if (!login_marker_name_ok(de->d_name))
			continue;

		n = snprintf(path, sizeof(path), "%s/%s", LOGIN_STAMP_DIR, de->d_name);
		if ((n < 0) || ((size_t)n >= sizeof(path)))
			continue;

		if ((lstat(path, &st) != 0) || (!S_ISREG(st.st_mode)))
			continue;

		if ((now >= st.st_mtime) &&
		    ((unsigned long)(now - st.st_mtime) >= LOGIN_MARKER_MAX_AGE))
			unlink(path);
	}

	closedir(dir);
}


static void login_session_remove(void)
{
	char path[96];
	int lockfd;

	login_cookie_expire();

	if ((authinfo[0] == '\0') || (client_addr[0] == '\0') || (!login_cookie_value_ok(login_cookie)))
		return;

	login_session_path(path, sizeof(path), login_cookie);

	lockfd = login_lock_acquire();
	if (lockfd < 0)
		return;

	unlink(path);
	login_lock_release(lockfd);
}

static void login_success_log_once(void)
{
	char token[LOGIN_COOKIE_LEN + 1];
	int lockfd;

	if ((authinfo[0] == '\0') || (client_addr[0] == '\0'))
		return;

	lockfd = login_lock_acquire();
	if (lockfd < 0)
		return;

	if (!login_marker_valid()) {
		/*
		 * New marker creation is the natural GC trigger: no directory scan
		 * is added to ordinary requests from an already-known GUI session.
		 */
		login_marker_gc();

		memset(token, 0, sizeof(token));
		login_new_token(token, sizeof(token));

		if (login_create_marker(token)) {
			login_cookie_set(token);
			logmsg(LOG_INFO, "login '%s' successful (GUI) from %s:%d", authinfo, client_addr, http_port);
		}
	}

	login_lock_release(lockfd);
}

static auth_t auth_check(const char *authorization)
{
	const char *u, *p;
	char* pass;
	int len;
	size_t encoded_len;

	/* basic authorization info? */
	if ((!authorization) || (strncmp(authorization, "Basic ", 6) != 0))
		return AUTH_NONE;

	encoded_len = strlen(authorization + 6);

	/*
	 * base64_*() uses int lengths, and authinfo needs one byte left for
	 * the terminating NUL appended below.
	 */
	if ((encoded_len > INT_MAX) || (base64_decoded_len((int)encoded_len) >= sizeof(authinfo)))
		return AUTH_BAD;

	/* decode it */
	len = base64_decode(authorization + 6, (unsigned char *)authinfo, (int)encoded_len);
	if ((len < 0) || ((size_t)len >= sizeof(authinfo)))
		return AUTH_BAD;
	authinfo[len] = '\0';

	/* split into user and password */
	pass = strchr(authinfo, ':');
	if (pass == (char*)0) {
		/* no colon? bogus auth info */
		return AUTH_NONE;
	}
	*pass++ = 0;

	/* is this the right user and password? */
	if (((u = nvram_get("http_username")) == NULL) || (*u == 0)) /* special case: empty username */
		u = USER_DEFAULT;

	if (((p = nvram_get("http_passwd")) == NULL) || (*p == 0)) /* special case: empty password */
		p = PASS_DEFAULT;

	if (strcmp(authinfo, u) == 0 && strcmp(pass, p) == 0) {
		return AUTH_OK;
	}
	else {
		login_session_remove();

		/* failed login msg to syslog */
		logmsg(LOG_WARNING, "login '%s' failed (GUI) from %s:%d", authinfo, client_addr, http_port);
	}

	return AUTH_BAD;
}

static int check_wif(int idx, int unit, int subunit, void *param)
{
	sta_info_t *sti = param;

	return (wl_ioctl(nvram_safe_get(wl_nvname("ifname", unit, subunit)), WLC_GET_VAR, sti, sizeof(*sti)) == 0);
}

#ifdef TOMATO64
static int is_wifi_client(char* mac)
{
	FILE *f1;
	FILE *f2;
	char buffer1[32];
	char buffer2[128];

	const char cmd[] = "iw dev | grep Interface | awk '{print $2}'";

	if ((f1 = popen(cmd, "r"))) {
		while (fgets(buffer1, sizeof(buffer1), f1)) {
			buffer1[strcspn(buffer1, "\n")] = 0;
			snprintf(buffer2, sizeof(buffer2), "iw dev %s station dump | grep -i %s", buffer1, mac);
			if((f2 = popen(buffer2, "r"))) {
				if (fgets(buffer2, sizeof(buffer2), f2) != NULL) {
					pclose(f2);
					pclose(f1);
					return 1;
				}
				pclose(f2);
			}
		}
		pclose(f1);
	}
	return 0;
}
#endif /* TOMATO64 */

#ifdef TOMATO64_BCM53XX
/*
 * Is this MAC associated to this wl.ko radio? iw does not know wl.ko's clients.
 * The request is built for each radio: the driver may overwrite it, even on error.
 */
static int is_wl_client(int idx, int unit, int subunit, void *param)
{
	char buf[WLC_IOCTL_SMLEN];

	memset(buf, 0, sizeof(buf));
	strlcpy(buf, "sta_info", sizeof(buf)); /* sta_info0<mac> */
	if (!ether_atoe((char *)param, (unsigned char *)buf + 9))
		return 0;

	return (wl_ioctl(nvram_safe_get(wl_nvname("ifname", unit, subunit)), WLC_GET_VAR, buf, sizeof(buf)) == 0);
}
#endif /* TOMATO64_BCM53XX */

static int check_wlaccess(void)
{
	char mac[32];
	char ifname[32];
	sta_info_t sti;

	if (nvram_get_int("web_wl_filter")) {
		if (get_client_info(mac, ifname)) {
#ifndef TOMATO64
			memset(&sti, 0, sizeof(sti));
			strlcpy((char *)&sti, "sta_info", sizeof(sti)); /* sta_info0<mac> */
			ether_atoe(mac, (unsigned char *)&sti + 9);
			if (foreach_wif(1, &sti, check_wif)) {
#elif defined(TOMATO64_BCM53XX)
			if (foreach_wif(1, mac, is_wl_client) || is_wifi_client(mac)) {
#else
			if (is_wifi_client(mac)) {
#endif /* TOMATO64 */
				if (nvram_get_int("debug_logwlac"))
					logmsg(LOG_WARNING, "wireless access from %s blocked", mac);

				return 0;
			}
		}
	}

	return 1;
}

/*
 * Match a single pattern against a string.
 * Supports ?, *, and ** wildcards.
 * This implementation is fully NON-RECURSIVE.
 */
static int match_single(const char *pattern, int patternlen, const char *string)
{
	const char *p = pattern; /* current position in pattern */
	const char *s = string; /* current position in string */

	const char *last_star_pat = NULL; /* position in pattern after last '*' */
	const char *last_star_str = NULL; /* position in string corresponding to that '*' */
	int double_star = 0; /* flag for '**' */

	while (1) {
		/* handle '*' and '**' wildcards */
		if (p - pattern < patternlen && *p == '*') {
			++p;
			double_star = 0;
			if (p - pattern < patternlen && *p == '*') {
				++p;
				double_star = 1; /* double-wildcard matches across '/' */
			}

			/* save positions for possible backtracking */
			last_star_pat = p;
			last_star_str = s;

			/* if '*' at the end of pattern, it matches everything */
			if (p - pattern >= patternlen)
				return 1;

			continue;
		}

		/* handle '?' wildcard (matches any single char except end of string) */
		if (p - pattern < patternlen && *p == '?') {
			if (*s == '\0')
				goto backtrack;

			++p; ++s;
			continue;
		}

		/* direct character match */
		if (p - pattern < patternlen && *p == *s) {
			if (*s == '\0')
				return 0; /* string ended but pattern did not */

			++p; ++s;
			continue;
		}

		/* if both pattern and string are fully consumed => success */
		if (p - pattern >= patternlen && *s == '\0')
			return 1;

		/* attempt to backtrack if mismatch occurs */
backtrack:
		if (last_star_pat) {
			/* advance string by one char from last saved star position */
			if (*last_star_str == '\0')
				return 0; /* nothing left to consume */

			/* for single '*' we cannot cross '/' */
			if (!double_star && *last_star_str == '/')
				return 0;

			++last_star_str;
			p = last_star_pat;
			s = last_star_str;
			continue;
		}

		return 0; /* no backtrack available -> failure */
	}
}

/*
 * Match string against multiple patterns separated by '|'.
 * Also fully NON-RECURSIVE.
 */
static int match(const char *pattern, const char *string)
{
	const char *start = pattern;
	const char *sep;
	int len;

	for (;;) {
		sep = strchr(start, '|'); /* find '|' separator */
		len = (sep ? sep - start : (int)strlen(start));

		if (match_single(start, len, string))
			return 1; /* match success */

		if (!sep)
			break; /* no more patterns */

		start = sep + 1;
	}

	return 0; /* none of the patterns matched */
}

/*
 * Validate whether an already opened descriptor may be served as a CFE dump.
 *
 * do_file() normally serves regular files only. /dev/mtd0ro is the only
 * intentional exception: it is a read-only MTD character device used to
 * download the bootloader/CFE image.
 *
 * This helper keeps that exception narrow. It allows the descriptor only if:
 *   - the requested path is exactly /dev/mtd0ro,
 *   - the opened object is a character device,
 *   - its device number matches the expected MTD0 read-only node,
 *   - it responds to MEMGETINFO as a real MTD device,
 *   - the reported MTD size is non-zero and within the global transfer limit.
 *
 * Returns 1 when the descriptor is allowed and stores the readable byte limit
 * in *limit. Returns 0 otherwise.
 */
static int is_allowed_cfe_mtd(int fd, const char *path, const struct stat *st, unsigned long *limit)
{
	mtd_info_t mi;

	if ((path == NULL) || (st == NULL) || (limit == NULL))
		return 0;

	if (strcmp(path, CFE_MTD_PATH) != 0)
		return 0;

	if (!S_ISCHR(st->st_mode))
		return 0;

	if ((major(st->st_rdev) != MTD_CHAR_MAJOR) || (minor(st->st_rdev) != CFE_MTD0RO_MINOR))
		return 0;

	memset(&mi, 0, sizeof(mi));

	if (ioctl(fd, MEMGETINFO, &mi) != 0)
		return 0;

	if ((mi.size == 0) || (mi.size > DO_FILE_MAX_BYTES))
		return 0;

	*limit = (unsigned long)mi.size;

	return 1;
}

/*
 * Serve a local file to the HTTP client.
 *
 * For normal web paths this function only serves regular files. This avoids
 * exposing special files such as devices, FIFOs, sockets or procfs/sysfs nodes.
 *
 * Symlink traversal is intentionally allowed because some existing callers
 * depend on it. Basic path traversal using ".." is still rejected before open().
 *
 * The only non-regular file allowed is /dev/mtd0ro, used for CFE download.
 * That path is validated separately by is_allowed_cfe_mtd() and is streamed
 * only up to the size reported by the MTD MEMGETINFO ioctl.
 *
 * The function uses open()/fstat()/read() instead of fopen()/fread() so the
 * opened object can be validated before data is sent and so a strict transfer
 * limit can be enforced for both regular files and MTD devices.
 */
void do_file(char *path)
{
	char buf[1024];
	ssize_t nr;
	size_t want;
	int fd;
	struct stat st;
	unsigned long limit, sent;

	if ((path == NULL) || (path[0] == '\0'))
		return;

	/* reject basic directory traversal */
	if (strstr(path, ".."))
		return;

	/*
	 * O_NONBLOCK avoids blocking indefinitely on some special files before
	 * fstat() can reject them. It has no effect for regular files.
	 */
	fd = open(path, O_RDONLY | O_NONBLOCK);

	if (fd < 0)
		return;

	if (fstat(fd, &st) != 0) {
		close(fd);
		return;
	}

	if (S_ISREG(st.st_mode)) {
		/*
		 * regular files use st_size as the transfer limit.
		 * this prevents accidental or malicious oversized downloads.
		 */
		if ((st.st_size < 0) || (st.st_size > (off_t)DO_FILE_MAX_BYTES)) {
			close(fd);
			return;
		}

		limit = (unsigned long)st.st_size;
	}
	else if (!is_allowed_cfe_mtd(fd, path, &st, &limit)) {
		/*
		 * reject all non-regular files except the explicitly validated
		 * /dev/mtd0ro CFE download case.
		 */
		close(fd);
		return;
	}

	/*
	 * stream at most 'limit' bytes. for regular files this is st_size.
	 * for /dev/mtd0ro this is the size reported by MEMGETINFO.
	 */
	sent = 0;

	while (sent < limit) {
		want = sizeof(buf);

		if ((limit - sent) < (unsigned long)want)
			want = (size_t)(limit - sent);

		nr = read(fd, buf, want);

		if (nr == 0)
			break;

		if (nr < 0) {
			if (errno == EINTR)
				continue;

			break;
		}

		if (web_write(buf, nr) < 0)
			break;

		sent += (unsigned long)nr;
	}

	close(fd);
}

static void handle_request(void)
{
	char line[10000], *cur;
	char *method, *path, *protocol, *authorization, *boundary, *useragent;
	char *cp;
	char *file;
	int len;
	const struct mime_handler *handler;
	int cl = 0;
	auth_t auth;

#ifdef TTYD_PROXY
	char *upgrade_header = NULL, *connection_header = NULL;
	char *ws_key_header = NULL;
	char *host_header = NULL, *origin_header = NULL;
#endif

	logmsg(LOG_DEBUG, "*** %s: IN ***", __FUNCTION__);

	/* initialize variables */
	header_sent = 0;
	authorization = boundary = useragent = NULL;
	login_cookie[0] = '\0';
	login_cookie_header[0] = '\0';
	memset(line, 0, sizeof(line));

	/* parse the first line of the request */
	if (!web_getline(line, sizeof(line))) {
		send_error(400, NULL, NULL);
		return;
	}

	logmsg(LOG_DEBUG, "*** %s: line: %s", __FUNCTION__, line);

	method = path = line;
	strsep(&path, " ");
	while (path && *path == ' ')
		path++;

	protocol = path;
	strsep(&protocol, " ");
	while (protocol && *protocol == ' ')
		protocol++;

	if (!path || !protocol) { /* avoid http server crash */
		send_error(400, NULL, NULL);
		return;
	}

	post = (strcasecmp(method, "post") == 0);
	if ((strcasecmp(method, "get") != 0) && !post) {
		send_error(501, NULL, NULL);
		return;
	}

	if (path[0] != '/') {
		send_error(400, NULL, NULL);
		return;
	}

	file = &(path[1]);

	logmsg(LOG_DEBUG, "*** %s: file: %s", __FUNCTION__, file);

	if ((cp = strchr(file, '?')) != NULL) {
		*cp = 0;
		setenv("QUERY_STRING", cp + 1, 1);
		webcgi_init(cp + 1);
	}

	logmsg(LOG_DEBUG, "*** %s: url : %s", __FUNCTION__, file);

	len = strlen(file);
	if ((file[0] == '/') || (strncmp(file, "..", 2) == 0) || (strstr(file, "/../") != NULL) || ((len >= 3) && (strcmp(file + len - 3, "/..") == 0))) {
		send_error(400, NULL, NULL);
		return;
	}

	if ((file[0] == '\0') || (file[len - 1] == '/') || (strcmp(file, "index.asp") == 0))
		file = "status-overview.asp";
	else if ((strcmp(file, "ext/") == 0) || (strcmp(file, "ext") == 0))
		file = "ext/index.asp";

#ifdef TTYD_PROXY
	/* Helper macro to strip trailing whitespace - CRITICAL for string comparisons */
	#define STRIP_TRAILING_WS(str) do { \
		char *end = (str) + strlen(str) - 1; \
		while (end > (str) && (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n')) \
			*end-- = '\0'; \
	} while (0)
#endif /* TTYD_PROXY */

	cp = protocol;
	strsep(&cp, " ");
	cur = protocol + strlen(protocol) + 1;

	while (web_getline(cur, line + sizeof(line) - cur)) {
		if ((strcmp(cur, "\n") == 0) || (strcmp(cur, "\r\n") == 0))
			break;
		else if (strncasecmp(cur, "Authorization:", 14) == 0) {
			cp = &cur[14];
			cp += strspn(cp, " \t");
			authorization = cp;
			cur = cp + strlen(cp) + 1;
			logmsg(LOG_DEBUG, "*** %s: httpd authorization: %s", __FUNCTION__, authorization);
		}
		else if (strncasecmp(cur, "User-Agent:", 11) == 0) {
			cp = &cur[11];
			cp += strspn(cp, " \t");
			useragent = cp;
			cur = cp + strlen(cp) + 1;
			logmsg(LOG_DEBUG, "*** %s: httpd user-agent: %s", __FUNCTION__, useragent);
		}
		else if (strncasecmp(cur, "Cookie:", 7) == 0) {
			cp = &cur[7];
			cp += strspn(cp, " \t");
			login_cookie_parse(cp);
			cur = cp + strlen(cp) + 1;
		}
		else if (strncasecmp(cur, "Content-Length:", 15) == 0) {
			char *end;
			unsigned long content_length;

			cp = &cur[15];
			cp += strspn(cp, " \t");

			if ((*cp < '0') || (*cp > '9')) {
				send_error(400, NULL, NULL);
				return;
			}

			errno = 0;
			content_length = strtoul(cp, &end, 10);
			while ((*end == ' ') || (*end == '\t'))
				end++;

			if ((errno == ERANGE) || (content_length > INT_MAX) || ((*end != '\0') && (*end != '\r') && (*end != '\n'))) {
				send_error(400, NULL, NULL);
				return;
			}

			cl = (int)content_length;
		}
		else if ((strncasecmp(cur, "Content-Type:", 13) == 0) && ((cp = strstr(cur, "boundary=")))) {
			boundary = &cp[9];
			for (cp = cp + 9; *cp && *cp != '\r' && *cp != '\n'; cp++);
			*cp = '\0';
			cur = ++cp;
			logmsg(LOG_DEBUG, "*** %s: boundary: %s", __FUNCTION__, boundary);
		}
#ifdef TTYD_PROXY
		else if (strncasecmp(cur, "Upgrade:", 8) == 0) {
			cp = &cur[8];
			cp += strspn(cp, " \t");
			upgrade_header = cp;
			STRIP_TRAILING_WS(cp);
			cur = upgrade_header + strlen(upgrade_header) + 1;
			logmsg(LOG_DEBUG, "*** %s: FOUND Upgrade header: '%s'", __FUNCTION__, upgrade_header);
		}
		else if (strncasecmp(cur, "Connection:", 11) == 0) {
			cp = &cur[11];
			cp += strspn(cp, " \t");
			connection_header = cp;
			STRIP_TRAILING_WS(cp);
			cur = connection_header + strlen(connection_header) + 1;
			logmsg(LOG_DEBUG, "*** %s: FOUND Connection header: '%s'", __FUNCTION__, connection_header);
		}
		else if (strncasecmp(cur, "Sec-WebSocket-Key:", 18) == 0) {
			cp = &cur[18];
			cp += strspn(cp, " \t");
			ws_key_header = cp;
			STRIP_TRAILING_WS(cp);
			cur = ws_key_header + strlen(ws_key_header) + 1;
			logmsg(LOG_DEBUG, "*** %s: WebSocket-Key: '%s'", __FUNCTION__, ws_key_header);
		}
		else if (strncasecmp(cur, "Host:", 5) == 0) {
			cp = &cur[5];
			cp += strspn(cp, " \t");
			host_header = cp;
			STRIP_TRAILING_WS(cp);
			cur = host_header + strlen(host_header) + 1;
		}
		else if (strncasecmp(cur, "Origin:", 7) == 0) {
			cp = &cur[7];
			cp += strspn(cp, " \t");
			origin_header = cp;
			STRIP_TRAILING_WS(cp);
			cur = origin_header + strlen(origin_header) + 1;
		}
#endif /* TTYD_PROXY */
	}

#ifdef TTYD_PROXY
	#undef STRIP_TRAILING_WS
#endif /* TTYD_PROXY */

	get_client_addr();
#ifdef TTYD_PROXY
	/* Check for WebSocket upgrade request */
	if (ttyd_is_websocket_upgrade(upgrade_header, connection_header)) {
		int auth_required = 0;
		if (ttyd_has_route(path, &auth_required)) {
			/* Check authentication if required */
			if (auth_required) {
				auth_t ws_auth = auth_check(authorization);
				if (ws_auth != AUTH_OK) {
					auth_fail(cl);
					return;
				}
			}

			if (!check_wlaccess()) {
				send_error(403, NULL, "Access denied");
				return;
			}

			/* Reject handshakes started by a foreign site (CSWSH) */
			if (!ttyd_origin_ok(origin_header, host_header)) {
				send_error(403, NULL, "Cross-origin WebSocket not allowed");
				return;
			}

			if (!ws_key_header || !*ws_key_header) {
				send_error(400, NULL, "Missing Sec-WebSocket-Key");
				return;
			}

			/* Handle WebSocket upgrade */
			if (ttyd_handle_websocket_upgrade(path, ws_key_header) < 0) {
				send_error(500, NULL, "WebSocket upgrade failed");
			}
			return; /* CRITICAL: Return immediately - do not continue processing */
		}
		else {
			logmsg(LOG_DEBUG, "*** %s: No WebSocket route found for path: %s", __FUNCTION__, path);
			/* Fall through to regular HTTP handling */
		}
	}

	/* Handle regular HTTP requests to console paths (NOT WebSocket upgrades) */
	/* This only runs if we didn't return above from WebSocket handling */
	if (ttyd_is_console_path(file)) {
		char *response = NULL;
		size_t response_len = 0;

		/* Authenticate before touching ttyd */
		if (auth_check(authorization) != AUTH_OK) {
			auth_fail(cl);
			return;
		}

		if (!check_wlaccess()) {
			send_error(403, NULL, "Access denied");
			return;
		}

		if (ttyd_handle_http_request(file, &response, &response_len) == 1) {
			web_write(response, response_len);
			free(response);
		}
		else {
			send_error(502, NULL, "Failed to connect to terminal service");
		}
		return;
	}
	/* not a console path, fall through to regular HTTP handling */
#endif /* TTYD_PROXY */
	auth = auth_check(authorization);

	if (auth == AUTH_BAD) {
		auth_fail(cl);
		return;
	}

	for (handler = &mime_handlers[0]; handler->pattern; handler++) {
		logmsg(LOG_DEBUG, "*** %s: handler->pattern: [%s] file: [%s]", __FUNCTION__, handler->pattern, file);

		if (match(handler->pattern, file)) {
			if ((handler->auth) && (auth != AUTH_OK)) {
				auth_fail(cl);
				return;
			}

			if (handler->auth)
				login_success_log_once();

			if (handler->input)
				handler->input(file, cl, boundary);

			eat_garbage();

			if (handler->mime_type != NULL)
				send_header(200, NULL, handler->mime_type, handler->cache);

			if (handler->output)
				handler->output(file);

			return;
		}
	}

	if (auth != AUTH_OK) {
		auth_fail(cl);
		return;
	}

	if (strcmp(file, "logout") == 0) { /* special case */
		wi_generic(file, cl, boundary);
		eat_garbage();
		login_session_remove();
		send_authenticate();

		/* send logout msg to syslog */
		logmsg(LOG_INFO, "logout '%s' successful (GUI) from %s:%d", authinfo, client_addr, http_port);
		send_error(404, NULL, "Goodbye");
		return;
	}

	send_error(404, NULL, NULL); /* not found */
}

#ifdef TCONFIG_HTTPS
static void save_cert(void)
{
	if (eval("tar", "-C", "/", "-czf", "/tmp/cert.tgz", "etc/cert.pem", "etc/key.pem") == 0) {
		if (nvram_set_file("https_crt_file", "/tmp/cert.tgz", 8192)) {
			nvram_set("crt_ver", HTTPS_CRT_VER);
			nvram_commit_x();
		}
	}
	unlink("/tmp/cert.tgz");
}

static void erase_cert(void)
{
	unlink("/etc/cert.pem");
	unlink("/etc/key.pem");
	unlink("/etc/server.pem");
	nvram_unset("https_crt_file");
	nvram_unset("https_crt_gen");
}

static void start_ssl(void)
{
	int i, lock, ok, retry, save;
	char t[32];
	char *cat_argv[] = { "cat", "/etc/key.pem", "/etc/cert.pem", NULL };

	lock = file_lock("httpd");

	/* avoid collisions if another httpd instance is initializing SSL cert */
	for (i = 1; i < 5; i++) {
		if (lock < 0)
			sleep(i * i);
		else
			i = 5;
	}

	if (nvram_match("https_crt_gen", "1"))
		erase_cert();

	retry = 1;
	while (1) {
		save = nvram_get_int("https_crt_save");

		if ((!f_exists("/etc/cert.pem")) || (!f_exists("/etc/key.pem"))
#if defined(USE_OPENSSL) && OPENSSL_VERSION_NUMBER >= 0x10100000L
		    || !mssl_cert_key_match("/etc/cert.pem", "/etc/key.pem")
#endif
		    || ((!nvram_get_int("https_crt_timeset")) && (time(NULL) > Y2K))) {
			ok = 0;
			if (save && nvram_match("crt_ver", HTTPS_CRT_VER)) {
				if (nvram_get_file("https_crt_file", "/tmp/cert.tgz", 8192)) {
					if (eval("tar", "-xzf", "/tmp/cert.tgz", "-C", "/", "etc/cert.pem", "etc/key.pem") == 0) {
						_eval(cat_argv, ">/etc/server.pem", 0, NULL);

#if defined(USE_OPENSSL) && OPENSSL_VERSION_NUMBER >= 0x10100000L
						/* check key and cert pair, if they are mismatched, regenerate key and cert */
						if (mssl_cert_key_match("/etc/cert.pem", "/etc/key.pem")) {
							logmsg(LOG_INFO, "mssl_cert_key_match : PASS");
#endif
							ok = 1;
#if defined(USE_OPENSSL) && OPENSSL_VERSION_NUMBER >= 0x10100000L
						}
#endif
					}
					unlink("/tmp/cert.tgz");
				}
			}

			if (!ok) {
				erase_cert();
				logmsg(LOG_INFO, "generating SSL certificate...");

				/* browsers seem to like this when the ip address moves... */
				if (!gen_urandom(t, NULL, sizeof(t), 0)) {
					logmsg(LOG_CRIT, "unable to read /dev/urandom for certificate generation");
					file_unlock(lock);
					return;
				}
				eval("gencert.sh", t);
			}
		}

		if ((save) && (*nvram_safe_get("https_crt_file")) == 0)
			save_cert();

		if (mssl_init("/etc/cert.pem", "/etc/key.pem")) {
			file_unlock(lock);
			return;
		}
		erase_cert();

		if (retry)
			logmsg(LOG_WARNING, "unable to start SSL");
		else
			logmsg(LOG_ERR, "unable to start SSL");

		if (!retry) {
			file_unlock(lock);
			exit(1);
		}
		retry = 0;
	}
}
#endif /* TCONFIG_HTTPS */

static void init_id(void)
{
	char s[128];

	if (strncmp(nvram_safe_get("http_id"), "TID", 3) != 0) {
		if (!gen_urandom(s, NULL, sizeof(s), 1)) {
			logmsg(LOG_CRIT, "unable to initialize HTTP request token from /dev/urandom");
			exit(1);
		}
		nvram_set("http_id", s);
	}

	nvram_unset("http_id_warn");
}

void check_id(const char *url)
{
	char s[72];
	char *i;
	char *u;

	if (!nvram_match("http_id", webcgi_safeget("_http_id", ""))) {
		memset(s, 0, sizeof(s));
		snprintf(s, sizeof(s), "%s,%ld", client_addr, time(NULL) & 0xFFC0);
		if (!nvram_match("http_id_warn", s)) {
			nvram_set("http_id_warn", s);

			strlcpy(s, webcgi_safeget("_http_id", ""), sizeof(s));
			i = js_string(s); /* quicky scrub */

			strlcpy(s, url, sizeof(s));
			u = js_string(s);

			if ((i != NULL) && (u != NULL)) {
				get_client_addr();
				logmsg(LOG_WARNING, "invalid ID '%s' from %s for /%s", i, client_addr, u);
			}
		}

		exit(1);
	}
}

static void add_listen_socket(const char *addr, int server_port, int do_ipv6, int do_ssl, unsigned int scope_id)
{
	int listenfd;
	struct sockaddr_storage sai_stor;

#ifdef TCONFIG_IPV6
	sa_family_t HTTPD_FAMILY = do_ipv6 ? AF_INET6 : AF_INET;
#else
#define HTTPD_FAMILY AF_INET
#endif

	memset(&sai_stor, 0, sizeof(sai_stor));

	if (listeners.count >= HTTP_MAX_LISTENERS) {
		logmsg(LOG_ERR, "number of listeners exceeded the max allowed (%d)", HTTP_MAX_LISTENERS);
		return;
	}

	if (server_port <= 0) {
		IF_TCONFIG_HTTPS(if (do_ssl) server_port = 443; else)
		server_port = 80;
	}

	if (server_port > 65535) {
		logmsg(LOG_ERR, "invalid port: %d", server_port);
		return;
	}

	if ((listenfd = socket(HTTPD_FAMILY, SOCK_STREAM, 0)) < 0) {
		logmsg(LOG_ERR, "create listening socket: %m");
		return;
	}
	fcntl(listenfd, F_SETFD, FD_CLOEXEC);

	setsockopt(listenfd, SOL_SOCKET, SO_REUSEADDR, &int_1, sizeof(int_1));

#ifdef TCONFIG_IPV6
	if (do_ipv6) {
		struct sockaddr_in6 *sai = (struct sockaddr_in6 *) &sai_stor;
		sai->sin6_family = HTTPD_FAMILY;
		sai->sin6_port = htons(server_port);
		if (addr && *addr)
			inet_pton(HTTPD_FAMILY, addr, &(sai->sin6_addr));
		else
			sai->sin6_addr = in6addr_any;
		sai->sin6_scope_id = scope_id;

		setsockopt(listenfd, IPPROTO_IPV6, IPV6_V6ONLY, &int_1, sizeof(int_1));
#ifdef TOMATO64
#ifdef IPV6_FREEBIND
		/* allow binding a LAN address that is still tentative (DAD) right after a prefix change */
		setsockopt(listenfd, IPPROTO_IPV6, IPV6_FREEBIND, &int_1, sizeof(int_1));
#endif /* IPV6_FREEBIND */
#endif /* TOMATO64 */
	} else
#endif /* TCONFIG_IPV6 */
	{
		struct sockaddr_in *sai = (struct sockaddr_in *) &sai_stor;
		sai->sin_family = HTTPD_FAMILY;
		sai->sin_port = htons(server_port);
		sai->sin_addr.s_addr = (addr && *addr) ? inet_addr(addr) : INADDR_ANY;
	}

	if (bind(listenfd, (struct sockaddr *)&sai_stor, sizeof(sai_stor)) < 0) {
		logmsg(LOG_ERR, "bind: [%s]:%d: %m", (addr && *addr) ? addr : (IF_TCONFIG_IPV6(do_ipv6 ? "::" :) ""), server_port);
		close(listenfd);
		return;
	}

	if (listen(listenfd, MAX_CONN_ACCEPT) < 0) {
		logmsg(LOG_ERR, "listen: %m");
		close(listenfd);
		return;
	}

	if (listenfd >= 0) {
		logmsg(LOG_DEBUG, "*** %s: added IPv%d listener [%d] for %s:%d, ssl=%d", __FUNCTION__, (do_ipv6 ? 6 : 4), listenfd, (addr && *addr) ? addr : "addr_any", server_port, do_ssl);

		listeners.listener[listeners.count].listenfd = listenfd;
		listeners.listener[listeners.count].port = server_port;
		listeners.listener[listeners.count++].ssl = do_ssl;
		FD_SET(listenfd, &listeners.lfdset);

		if (maxfd < listenfd)
			maxfd = listenfd;
	}
}

#ifdef TOMATO64_BE14000
#define HTTPD_PANEL_SOCK	"/var/run/httpd.sock"

/*
 * The front panel reads the JSON API through this, whatever the LAN
 * listeners are set to: plain HTTP even when they are HTTPS-only, no port to
 * collide with, and nothing on the network. Requests still need the admin
 * credentials.
 */
static void add_listen_unix(const char *path)
{
	struct sockaddr_un sau = { .sun_family = AF_UNIX };
	int listenfd;

	if (listeners.count >= HTTP_MAX_LISTENERS) {
		logmsg(LOG_ERR, "number of listeners exceeded the max allowed (%d)", HTTP_MAX_LISTENERS);
		return;
	}

	strlcpy(sau.sun_path, path, sizeof(sau.sun_path));
	unlink(path); /* left behind by the previous httpd */

	if ((listenfd = socket(AF_UNIX, SOCK_STREAM, 0)) < 0) {
		logmsg(LOG_ERR, "create listening socket: %m");
		return;
	}
	fcntl(listenfd, F_SETFD, FD_CLOEXEC);

	if ((bind(listenfd, (struct sockaddr *)&sau, sizeof(sau)) < 0) ||
	    (chmod(path, 0600) < 0) ||
	    (listen(listenfd, MAX_CONN_ACCEPT) < 0)) {
		logmsg(LOG_ERR, "listen: %s: %m", path);
		close(listenfd);
		return;
	}

	logmsg(LOG_DEBUG, "*** %s: added listener [%d] for %s", __FUNCTION__, listenfd, path);

	listeners.listener[listeners.count].listenfd = listenfd;
	listeners.listener[listeners.count].port = 0; /* no TCP port: logged/hashed as 0 */
	listeners.listener[listeners.count++].ssl = 0;
	FD_SET(listenfd, &listeners.lfdset);

	if (maxfd < listenfd)
		maxfd = listenfd;
}
#endif /* TOMATO64_BE14000 */

static void listen_wan(char* wan, wanface_list_t wanXfaces, int wanport)
{
	int i;
	char *ip;

	if (check_wanup(wan)) {
		memcpy(&wanXfaces, get_wanfaces(wan), sizeof(wanXfaces));
		for (i = 0; i < wanXfaces.count; ++i) {
			ip = wanXfaces.iface[i].ip;
			if (!(*ip) || strcmp(ip, "0.0.0.0") == 0)
				continue;

			add_listen_socket(ip, wanport, 0, nvram_get_int("remote_mgt_https"), 0);
		}
	}
}

static void setup_listeners(int do_ipv6)
{
	char ipaddr[BRIDGE_COUNT][INET6_ADDRSTRLEN] = {{0}};
	int http_lan_listeners = nvram_get_int("http_lan_listeners"); /* Enable listeners: bit 0 = LAN1, bit 1 = LAN2, bit 2 = LAN3, 1 == TRUE, 0 == FALSE */
#ifdef TCONFIG_IPV6
	char lladdr[INET6_ADDRSTRLEN] = {0};
	const char *lan_ifname, *wanaddr;
	unsigned int ll_scope = 0;
#endif
	int wanport = nvram_get_int("http_wanport");
	IF_TCONFIG_IPV6(int wan6port = wanport);
	int i, j, lanport;
	char buf[8];
	wanface_list_t wanfaces[MWAN_MAX];

#ifdef TCONFIG_IPV6
	/* get the configured routable IPv6 address from the lan iface.
	 * add_listen_socket() will fall back to in6addr_any
	 * if NULL or empty address is returned
	 */
	if (do_ipv6) {
		lan_ifname = nvram_safe_get("lan_ifname");
		strlcpy(ipaddr[0], getifaddr((char *)lan_ifname, AF_INET6, 0) ? : "", sizeof(ipaddr[0]));

		/*
		 * A link-local bind needs the LAN interface scope. If no routable
		 * address exists, the existing in6addr_any listener already covers
		 * link-local traffic and a second socket would be redundant.
		 */
		if (*ipaddr[0] && (ll_scope = if_nametoindex(lan_ifname)) != 0)
			strlcpy(lladdr, getifaddr((char *)lan_ifname, AF_INET6, 1) ? : "", sizeof(lladdr));
	}
	else
#endif /* TCONFIG_IPV6 */
		strlcpy(ipaddr[0], nvram_safe_get("lan_ipaddr"), sizeof(ipaddr[0]));

	for (i = 1; i < BRIDGE_COUNT; i++)
	{
		char b[16];
#ifdef TCONFIG_IPV6
		char *nv;
		if (do_ipv6) {
			nv = bridge_nvram_get(i, "ifname", b, sizeof(b));
			if (strncmp(nv, "br", 2) == 0) {
				strlcpy(ipaddr[i], getifaddr(nv, AF_INET6, 0) ? : "", sizeof(ipaddr[i]));
			}
			else {
				strlcpy(ipaddr[i], "", sizeof(ipaddr[i]));
			}
		} else
#endif /* TCONFIG_IPV6 */
		{
			strlcpy(ipaddr[i], bridge_nvram_get(i, "ipaddr", b, sizeof(b)), sizeof(ipaddr[i]));
		}
	}

	if (nvram_get_int("http_enable")) {
		lanport = nvram_get_int("http_lanport");
		add_listen_socket(ipaddr[0], lanport, do_ipv6, 0, 0);
		for(i = 1; i < BRIDGE_COUNT; i++)
		{
			if ((strcmp(ipaddr[i], "") != 0) && (http_lan_listeners & (1 << (i-1)))) /* check for LAN1, LAN2, LAN3 */
				add_listen_socket(ipaddr[i], lanport, do_ipv6, 0, 0);
		}

		IF_TCONFIG_IPV6(if (do_ipv6 && wanport == lanport) wan6port = 0);
	}

#ifdef TCONFIG_HTTPS
	if (nvram_get_int("https_enable")) {
		do_ssl = 1;
		lanport = nvram_get_int("https_lanport");
		add_listen_socket(ipaddr[0], lanport, do_ipv6, 1, 0);
		for(i = 1; i < BRIDGE_COUNT; i++)
		{
			if ((strcmp(ipaddr[i], "") != 0) && (http_lan_listeners & (1 << (i-1)))) /* check for LAN1, LAN2, LAN3 */
				add_listen_socket(ipaddr[i], lanport, do_ipv6, 1, 0);
		}

		IF_TCONFIG_IPV6(if (do_ipv6 && wanport == lanport) wan6port = 0);
	}
#endif /* TCONFIG_HTTPS */

	/* remote management */
	if ((wanport) && nvram_get_int("remote_management")) {
		IF_TCONFIG_HTTPS(if (nvram_get_int("remote_mgt_https")) do_ssl = 1);
#ifdef TCONFIG_IPV6
		if (do_ipv6) {
			if (*ipaddr[0] && wan6port)
				add_listen_socket(ipaddr[0], wan6port, 1, nvram_get_int("remote_mgt_https"), 0);

			if (*ipaddr[0] || wan6port) {
				/* get the IPv6 address from wan iface */
				wanaddr = getifaddr((char *)get_wan6face(), AF_INET6, 0);
				if (wanaddr && *wanaddr && strcmp(wanaddr, ipaddr[0]) != 0)
					add_listen_socket(wanaddr, wanport, 1, nvram_get_int("remote_mgt_https"), 0);
			}
		} else
#endif /* TCONFIG_IPV6 */
		{
			for (j = 1; j <= MWAN_MAX; j++) {
				memset(buf, 0, sizeof(buf));
				snprintf(buf, sizeof(buf), (j == 1 ? "wan" : "wan%d"), j);
				listen_wan(buf, wanfaces[j - 1], wanport);
			}
		}
	}
#ifdef TCONFIG_IPV6
	/*
	 * Add the link-local socket after all existing listeners so the optional
	 * listener cannot displace an existing one at HTTP_MAX_LISTENERS.
	 */
	if (do_ipv6 && *lladdr && ll_scope) {
		if (nvram_get_int("http_enable"))
			add_listen_socket(lladdr, nvram_get_int("http_lanport"), 1, 0, ll_scope);
#ifdef TCONFIG_HTTPS
		if (nvram_get_int("https_enable"))
			add_listen_socket(lladdr, nvram_get_int("https_lanport"), 1, 1, ll_scope);
#endif
	}
#endif /* TCONFIG_IPV6 */

#ifdef TOMATO64_BE14000
	if (!do_ipv6)
		add_listen_unix(HTTPD_PANEL_SOCK);
#endif /* TOMATO64_BE14000 */
}

static void close_listen_sockets(void)
{
	int i;

	for (i = listeners.count - 1; i >= 0; --i) {
		if (listeners.listener[i].listenfd >= 0)
			close(listeners.listener[i].listenfd);
	}
	listeners.count = 0;
	FD_ZERO(&listeners.lfdset);
	maxfd = -1;
}

int main(int argc, char **argv)
{
	FILE *pid_fp;
	int c;
	fd_set rfdset;
	int i;
	struct sockaddr_storage sai;
	socklen_t sz;
	char bind[128];
	char *port = NULL;
#ifdef TCONFIG_IPV6
	int ip6 = 0;
#else
#define ip6 0
#endif

	openlog("httpd", LOG_PID, LOG_DAEMON);

	do_ssl = 0;
	listeners.count = 0;
	FD_ZERO(&listeners.lfdset);
	memset(bind, 0, sizeof(bind));

	if (argc) {
		while ((c = getopt(argc, argv, "Np:s:")) != -1) {
			switch (c) {
			case 'N':
				disable_maxage = 1;
				break;
			case 'p':
			case 's':
				/* [addr:]port */
				if ((port = strrchr(optarg, ':')) != NULL) {
					if ((optarg[0] == '[') && (port > optarg) && (port[-1] == ']'))
						memcpy(bind, optarg + 1, MIN(sizeof(bind) - 1, (unsigned int) (port - optarg) - 2));
					else
						memcpy(bind, optarg, MIN(sizeof(bind) - 1, (unsigned int) (port - optarg)));
					port++;
				}
				else
					port = optarg;

				IF_TCONFIG_HTTPS(if (c == 's') do_ssl = 1);
				IF_TCONFIG_IPV6(ip6 = (*bind && strchr(bind, ':')));
				add_listen_socket(bind, atoi(port), ip6, (c == 's'), 0);

				memset(bind, 0, sizeof(bind));
				break;
			default:
				fprintf(stderr, "ERROR: unknown option %c\n", c);
				break;
			}
		}
	}

	setup_listeners(0);
	IF_TCONFIG_IPV6(if (ipv6_enabled() && nvram_get_int("http_ipv6")) setup_listeners(1)); /* Listen on IPv6 if enabled via GUI admin-access.asp; Check IPv6 first! */

	if (listeners.count == 0) {
		logmsg(LOG_ERR, "can't bind to any address");
		return 1;
	}

	IF_TCONFIG_HTTPS(if (do_ssl) start_ssl());

	init_id();

#ifdef TTYD_PROXY
    if (ttyd_init() < 0) {
        logmsg(LOG_WARNING, "Failed to initialize WebSocket support");
    }
#endif /* TTYD_PROXY */
	if (daemon(1, 1) == -1) {
		logmsg(LOG_ERR, "daemon: %m");
		return 0;
	}

	if (!(pid_fp = fopen(pidfile, "w"))) {
		logerr(__FUNCTION__, __LINE__, pidfile);
		return errno;
	}
	fprintf(pid_fp, "%d", getpid());
	fclose(pid_fp);

	signal(SIGPIPE, SIG_IGN);
	signal(SIGALRM, SIG_IGN);
	signal(SIGHUP, SIG_IGN);
	signal(SIGCHLD, SIG_IGN);

	for (;;) {
		/* Do a select() on at least one and possibly many listen fds.
		 * If there's only one listen fd then we could skip the select
		 * and just do the (blocking) accept(), saving one system call;
		 * that's what happened up through version 1.18. However there
		 * is one slight drawback to that method: the blocking accept()
		 * is not interrupted by a signal call. Since we definitely want
		 * signals to interrupt a waiting server, we use select() even
		 * if there's only one fd.
		 */
		rfdset = listeners.lfdset;
		if (select(maxfd + 1, &rfdset, NULL, NULL, NULL) < 0) {
			if (errno != EINTR && errno != EAGAIN)
				sleep(1);

			continue;
		}

		for (i = listeners.count - 1; i >= 0; --i) {
			if (listeners.listener[i].listenfd < 0 || !FD_ISSET(listeners.listener[i].listenfd, &rfdset))
				continue;

			do_ssl = 0;
			sz = sizeof(sai);

			connfd = accept(listeners.listener[i].listenfd, (struct sockaddr *)&sai, &sz);
			if (connfd < 0) {
				continue;
			}

			if (!wait_action_idle(10)) {
				logmsg(LOG_WARNING, "router is busy");
				continue;
			}

			if (fork() == 0) {
				IF_TCONFIG_HTTPS(do_ssl = listeners.listener[i].ssl);
				http_port = listeners.listener[i].port;
				close_listen_sockets();
				webcgi_init(NULL);

				clientsai = sai;
#ifdef TOMATO64_BE14000
				/* The rest of httpd only knows IP clients: a local one is 127.0.0.1. */
				if (sai.ss_family == AF_UNIX) {
					struct sockaddr_in *lo = (struct sockaddr_in *)&clientsai;

					memset(&clientsai, 0, sizeof(clientsai));
					lo->sin_family = AF_INET;
					lo->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
				}
#endif /* TOMATO64_BE14000 */
				if (!check_wlaccess())
					exit(0);

				struct timeval tv;
				tv.tv_sec = MAX_CONN_TIMEOUT;
				tv.tv_usec = 0;

				/* set receive/send timeouts */
				setsockopt(connfd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
				setsockopt(connfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

				/* set the KEEPALIVE option to cull dead connections */
				setsockopt(connfd, SOL_SOCKET, SO_KEEPALIVE, &int_1, sizeof(int_1));

				fcntl(connfd, F_SETFD, FD_CLOEXEC);

				if (web_open())
					handle_request();

				web_close();
				exit(0);
			}
			close(connfd);
		}
	}
#ifdef TTYD_PROXY
    ttyd_cleanup();
#endif /* TTYD_PROXY */
	close_listen_sockets();

	return 0;
}
