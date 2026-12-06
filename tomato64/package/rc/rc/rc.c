/*
 *
 * Tomato Firmware
 * Copyright (C) 2006-2009 Jonathan Zarate
 *
 * Fixes/updates (C) 2018 - 2026 pedro
 * https://freshtomato.org/
 *
 */


#include "rc.h"

#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
 #include <netdb.h>
 #include <sys/time.h>
 #include <sys/socket.h>
 #include <poll.h>
 #include <sys/wait.h>
#endif
#ifdef TOMATO64
#include <sys/time.h>
#endif /* TOMATO64 */

/* needed by logmsg() */
#define LOGMSG_DISABLE	DISABLE_SYSLOG_OSM
#define LOGMSG_NVDEBUG	"rc_debug"


#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
 const char ks_dir[]      = "/tmp/kill-switch";
 const char ks_fqdns_fn[] = "fqdns";
 /* Staged FQDN snapshot: published after successful firewall installation */
 static char ks_staged_fqdns[BUF_SIZE_128];
 static int ks_staged_ready;
 static int ks_any_fqdn;
 static int ks_pending_fqdn;
 static int ks_post_commit_ok;

#endif

#ifdef DEBUG_RCTEST
/* used for various testing */
static int rctest_main(int argc, char *argv[])
{
	if (argc < 2)
		printf("test what?\n");
	else {
		printf("%s\n", argv[1]);

		if (strcmp(argv[1], "foo") == 0) {
		}
		else if (strcmp(argv[1], "qos") == 0)
			start_qos();

#ifdef TCONFIG_FANCTRL
		else if (strcmp(argv[1], "phy_tempsense") == 0) {
			stop_phy_tempsense();
			start_phy_tempsense();
		}
#endif
#ifdef TCONFIG_IPV6
		else if (strcmp(argv[1], "6rd") == 0) {
			stop_6rd_tunnel();
			start_6rd_tunnel();
		}
#endif
#ifdef DEBUG_IPTFILE
		else if (strcmp(argv[1], "iptfile") == 0)
			create_test_iptfile();
#endif
		else
			printf("what?\n");
	}
	return 0;
}
#endif /* DEBUG_RCTEST */

static int hotplug_main(int argc, char *argv[])
{
	if (argc >= 2) {
		if (strcmp(argv[1], "net") == 0)
			hotplug_net();
#ifdef TCONFIG_USB
		else if (strcmp(argv[1], "usb") == 0)
			hotplug_usb();
		else if (strcmp(argv[1], "block") == 0)
			hotplug_usb();
#endif
	}
	return 0;
}

#ifdef TOMATO64
static int arpbind_main(int argc, char *argv[])
{
	start_arpbind();
	return 0;
}
#endif /* TOMATO64 */

static int rc_main(int argc, char *argv[])
{
	if (argc < 2)
		return 0;
	if (strcmp(argv[1], "start") == 0)
		return kill(1, SIGUSR2);
	if (strcmp(argv[1], "stop") == 0)
		return kill(1, SIGINT);
	if (strcmp(argv[1], "restart") == 0)
		return kill(1, SIGHUP);

	return 0;
}

/*
 * Checks whether a wireless interface is an enabled station interface.
 *
 * @param idx      wireless iterator index (unused)
 * @param unit     wireless unit
 * @param subunit  wireless virtual interface index
 * @param param    wireless iterator context (unused)
 * @return         1 when the interface is enabled in station mode, otherwise 0
 */
int is_sta(int idx, int unit, int subunit, void *param)
{
	return nvram_match(wl_nvname("mode", unit, subunit), "sta") &&
	       nvram_match(wl_nvname("bss_enabled", unit, subunit), "1");
}

void chains_log_detection(void)
{
	int n;

	n = nvram_get_int("log_in");
	chain_in_drop = (n & 1) ? "logdrop" : "DROP";
	chain_in_accept = (n & 2) ? "logaccept" : "ACCEPT";

	n = nvram_get_int("log_out");
	chain_out_drop = (n & 1) ? "logdrop" : "DROP";
	chain_out_reject = (n & 1) ? "logreject" : "REJECT --reject-with tcp-reset";
	chain_out_accept = (n & 2) ? "logaccept" : "ACCEPT";
	//if (nvram_match("nf_drop_reset", "1")) chain_out_drop = chain_out_reject;
}

void fix_chain_in_drop(void)
{
	char buf[BUF_SIZE_8];

	chains_log_detection();

	/* if logging - readd the logdrop rule at the end of the INPUT chain */
	if (*chain_in_drop == 'l') {
		snprintf(buf, BUF_SIZE_8, "%s", chain_in_drop);

		eval("iptables", "-D", "INPUT", "-j", buf);
		eval("iptables", "-A", "INPUT", "-j", buf);
#ifdef TCONFIG_IPV6
		if (ipv6_enabled()) {
			eval("ip6tables", "-D", "INPUT", "-j", buf);
			eval("ip6tables", "-A", "INPUT", "-j", buf);
		}
#endif
	}
}

/* copy env to nvram
 * returns 1 if new/changed, 0 if not changed/no env
 */
int env2nv(char *env, char *nv)
{
	char *value;
	if ((value = getenv(env)) != NULL) {
		if (!nvram_match(nv, value)) {
			nvram_set(nv, value);
			return 1;
		}
	}

	return 0;
}

/* serialize (re-)starts from GUI, avoid zombies */
int serialize_restart(char *service, int start)
{
	char s[BUF_SIZE_32];
	char *pos;
	unsigned int index = 0;
	pid_t pid, pid_rc = getpid();

	/* replace '-' with '_' otherwise exec_service() will fail */
	strlcpy(s, service, BUF_SIZE_32);
	if ((pos = strstr(s, "-")) != NULL) {
		index = pos - s;
		s[index] = '\0';
		strlcat(s, "_", BUF_SIZE_32);
		strlcat(s, service + index + 1, BUF_SIZE_32);
	}
	logmsg(LOG_DEBUG, "*** %s: IN - service: %s %s - PID[rc]: %d", __FUNCTION__, service, (start ? "start" : "stop"), pid_rc);

	if (start == 1) {
		if (pid_rc != 1) {
			logmsg(LOG_DEBUG, "*** %s: call start_service(%s) - PID[rc]: %d", __FUNCTION__, s, pid_rc);
			start_service(s);
			return 1;
		}
		if ((pid = pidof(service)) > 0) {
			logmsg(LOG_WARNING, "service: %s already running; its PID: %d", s, pid);
			return 1;
		}
#ifdef TCONFIG_WIREGUARD
		/* special case: wireguard */
		if (strncmp(service, "wireguard", 9) == 0) {
			snprintf(s, BUF_SIZE_32, "wg%d", atoi(&service[9]));
			if (if_nametoindex(s)) {
				logmsg(LOG_WARNING, "service: %s already running; interface %s is up", service, s);
				return 1;
			}
		}
#endif
	}
	else {
		if (pid_rc != 1) {
			logmsg(LOG_DEBUG, "*** %s: call stop_service(%s) - PID[rc]: %d", __FUNCTION__, s, pid_rc);
			stop_service(s);
			return 1;
		}
	}

	return 0;
}

/* replace -A, -I and -N in the FW script with -D and execute it */
void run_del_firewall_script(const char *infile, char *outfile)
{
	FILE *ifp, *ofp;
	char line[BUF_SIZE_128];
	char *p;

	ifp = fopen(infile, "r");
	ofp = fopen(outfile, "w+");
	if (!ifp || !ofp) {
		if (ifp) fclose(ifp);
		if (ofp) {
			fclose(ofp);
			unlink(outfile);
		}
		logmsg(LOG_DEBUG, "*** %s: no iptable rules, file: %s!", __FUNCTION__, infile);
		return;
	}

	while (fgets(line, BUF_SIZE_128, ifp)) {
		for (p = line; *p; ++p) {
			if (*p == '-' && (p[1] == 'A' || p[1] == 'I' || p[1] == 'N')) {
				p[1] = 'D';
			}
		}
		fputs(line, ofp);
	}
	fclose(ifp);
	fclose(ofp);

	chmod(outfile, (S_IRUSR | S_IWUSR | S_IXUSR));

	if (eval(outfile))
		logmsg(LOG_DEBUG, "*** %s: unable to remove iptable rules, file: %s!", __FUNCTION__, infile);
	else
		logmsg(LOG_DEBUG, "*** %s: iptable rules have been removed, file: %s", __FUNCTION__, infile);

	unlink(outfile);
}

#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
/*
 * Validates and normalizes IPv4 input in two accepted forms: single IPv4 with optional prefix-length or an IPv4 range
 * @param	str	pointer to a string to inspect and parse
 * @param	out	pointer to a buffer where the function writes the normalized result
 * @param	outlen	size of the out buffer
 * @return	1 if str is a valid IPv4 or IPv4/mask; out receives a normalized string in the form A.B.C.D/n with n coerced into semantics, defaulting to /32 when absent or invalid
 *		2 if str is a valid IPv4 range "A.B.C.D-E.F.G.H" with no internal whitespace and both addresses in the same /24; out receives the unchanged "A.B.C.D-E.F.G.H"
 * 		0 if str is something else (FQDN?)
 */
static int check_string(const char *str, char *out, size_t outlen)
{
	struct in_addr a, b;
	const char *p, *end, *slash, *dash, *q, *m;
	char ip[INET_ADDRSTRLEN];
	size_t len, ip_len, l_len, r_len;
	long mask_val;
	uint32_t na, nb;

	/* trim whitespace at the ends of the entire input */
	p = str;
	while (*p && isspace((unsigned char)*p))
		p++;

	end = str + strlen(str);
	while (end > p && isspace((unsigned char)end[-1]))
		end--;

	if (p >= end)
		return 0;

	/* 1: detect IPv4 range "A-B" (exactly one '-'; no spaces in the middle; the first 3 octets of both IP addresses must be the same) */
	len = (size_t)(end - p);
	dash = memchr(p, '-', len);
	if (dash) {
		/* there must be exactly one '-' */
		if (memchr(dash + 1, '-', (size_t)((p + len) - (dash + 1))))
			return 0;

		/* no whitespace in the entire "A-B" fragment */
		for (q = p; q < p + len; q++) {
			if (isspace((unsigned char)*q))
				return 0;
		}

		if ((dash == p) || (dash == p + len - 1))
			return 0;

		/* separate the left and right sides, each must be valid IPv4 */
		l_len = (size_t)(dash - p);
		r_len = len - l_len - 1;
		if ((l_len == 0) || (r_len == 0) || (l_len >= INET_ADDRSTRLEN) || (r_len >= INET_ADDRSTRLEN))
			return 0;

		/* left side */
		memset(ip, 0, INET_ADDRSTRLEN); /* reset */
		memcpy(ip, p, l_len);
		ip[l_len] = '\0';
		if (inet_pton(AF_INET, ip, &a) != 1)
			return 0;

		/* right side */
		memset(ip, 0, INET_ADDRSTRLEN); /* reset */
		memcpy(ip, dash + 1, r_len);
		ip[r_len] = '\0';
		if (inet_pton(AF_INET, ip, &b) != 1)
			return 0;

		/* checking if both addresses are in the same /24 */
		na = ntohl(a.s_addr);
		nb = ntohl(b.s_addr);
		if ((na & 0xFFFFFF00u) != (nb & 0xFFFFFF00u))
			return 0;

		if (len + 1 > outlen)
			return 0;

		memcpy(out, p, len);
		out[len] = '\0';

		return 2;
	}

	/* 2: IPv4 address form with optional "/prefix" */

	/* split optional mask "/n" */
	slash = memchr(p, '/', (size_t)(end - p));
	ip_len = (size_t)((slash ? slash : end) - p);
	while (ip_len > 0 && isspace((unsigned char)p[ip_len - 1]))
		ip_len--;

	if ((ip_len == 0) || (ip_len >= INET_ADDRSTRLEN))
		return 0;

	memset(ip, 0, INET_ADDRSTRLEN); /* reset */
	memcpy(ip, p, ip_len);
	ip[ip_len] = '\0';

	mask_val = -1;
	if (slash) {
		m = slash + 1;
		while (m < end && isspace((unsigned char)*m))
			m++;

		while (end > m && isspace((unsigned char)end[-1]))
			end--;

		if (m >= end)
			return 0;

		mask_val = 0;
		for (q = m; q < end; q++) {
			if (!isdigit((unsigned char)*q))
				return 0;

			/* Values greater than 32 will be coerced to /32. Avoid overflow */
			if (mask_val <= 32)
				mask_val = mask_val * 10 + (*q - '0');
		}
		if (q != end)
			return 0;
	}

	/* check the correctness of IP address */
	if (inet_pton(AF_INET, ip, &a) == 1) {
		if ((mask_val < 0) || (mask_val > 32)) /* in case of wrong mask, use single address */
			mask_val = 32;

		if (snprintf(out, outlen, "%s/%ld", ip, mask_val) < 0)
			return 0;

		return 1;
	}

	return 0;
}

typedef struct {
	int family;
	char addr[INET6_ADDRSTRLEN];
} ip_addr;

static int eq_ip(const ip_addr *a, const ip_addr *b)
{
	return a->family == b->family && strcmp(a->addr, b->addr) == 0;
}

/*
 * One DNS lookup runs in a child process so a uClibc resolver timeout never
 * interrupts getaddrinfo() via a non-local jump from a signal handler.
 *
 * AF_UNIX/SOCK_DGRAM carries one bounded result message atomically.
 * The parent polls with a CLOCK_MONOTONIC deadline and kills/reaps the child
 * when the deadline expires.
 */
#define KS_DNS_MAX_ADDRS 128

typedef struct {
	int rc;
	size_t count;
	ip_addr addrs[KS_DNS_MAX_ADDRS];
} ks_dns_reply;

/*
 * Called only in the short-lived resolver child.
 * Returns: 0 success; 2 DNS error; 3 internal/capacity error; 4 no addresses.
 */
static void resolve_fqdn_sync(const char *host, ks_dns_reply *reply)
{
	struct addrinfo hints = { 0 }, *res = NULL, *rp;
	ip_addr cand;
	size_t i;
	int err;

	hints.ai_family = AF_UNSPEC;     /* IPv4 and IPv6 */
	hints.ai_flags  = AI_ADDRCONFIG; /* return only families used locally */
	reply->rc = 2;
	err = getaddrinfo(host, NULL, &hints, &res);
	if (err) {
		if (err != EAI_AGAIN)
			logmsg(LOG_DEBUG, "*** %s: DNS error: %s", __FUNCTION__, gai_strerror(err));

		return;
	}

	reply->rc = 4;
	for (rp = res; rp; rp = rp->ai_next) {
#ifdef TCONFIG_IPV6
		if (rp->ai_family != AF_INET && (!ipv6_enabled() || rp->ai_family != AF_INET6))
			continue;
#else
		if (rp->ai_family != AF_INET)
			continue;
#endif
		if (getnameinfo(rp->ai_addr, rp->ai_addrlen, cand.addr, sizeof(cand.addr), NULL, 0, NI_NUMERICHOST) != 0)
			continue;
		cand.family = rp->ai_family;
		for (i = 0; i < reply->count && !eq_ip(&cand, &reply->addrs[i]); i++);
		if (i < reply->count)
			continue;
		if (reply->count == KS_DNS_MAX_ADDRS) {
			reply->rc = 3;
			break;
		}
		reply->addrs[reply->count++] = cand;
		reply->rc = 0;
	}
	freeaddrinfo(res);
}

/* Run getaddrinfo() in a child with a monotonic timeout and one datagram reply */
static int resolve_fqdn(const char *host, ip_addr **out_addrs, size_t *out_count, int timeout_ms)
{
	int sv[2], pr, status, got = 0;
	pid_t child;
	struct pollfd pfd;
	struct timespec start, now;
	ks_dns_reply reply;
	long long elapsed;
	ssize_t nread;

	*out_addrs = NULL;
	*out_count = 0;
	if (timeout_ms <= 0 || clock_gettime(CLOCK_MONOTONIC, &start) != 0 || socketpair(AF_UNIX, SOCK_DGRAM, 0, sv) != 0)
		return 3;

	child = fork();
	if (child < 0) {
		close(sv[0]);
		close(sv[1]);
		return 3;
	}
	if (child == 0) {
		close(sv[0]);
		memset(&reply, 0, sizeof(reply));
		resolve_fqdn_sync(host, &reply);
		nread = send(sv[1], &reply, sizeof(reply), MSG_NOSIGNAL);
		_exit(nread == (ssize_t)sizeof(reply) ? 0 : 1);
	}
	close(sv[1]);
	pfd.fd = sv[0];
	pfd.events = POLLIN;
	while (clock_gettime(CLOCK_MONOTONIC, &now) == 0) {
		elapsed = (long long)(now.tv_sec - start.tv_sec) * 1000 + (now.tv_nsec - start.tv_nsec) / 1000000;
		if (elapsed >= timeout_ms)
			break;

		pfd.revents = 0;
		pr = poll(&pfd, 1, timeout_ms - (int)(elapsed < 0 ? 0 : elapsed));
		if (pr < 0 && errno == EINTR)
			continue;

		if (pr > 0 && (pfd.revents & POLLIN)) {
			do {
				nread = recv(sv[0], &reply, sizeof(reply), MSG_DONTWAIT);
			} while (nread < 0 && errno == EINTR);
			got = nread == (ssize_t)sizeof(reply);
		}
		break;
	}
	close(sv[0]);
	if (!got)
		kill(child, SIGKILL);

	while (waitpid(child, &status, 0) < 0 && errno == EINTR);
	if (!got)
		return 1;

	if (reply.rc != 0)
		return reply.rc >= 2 && reply.rc <= 4 ? reply.rc : 3;

	if (!reply.count || reply.count > KS_DNS_MAX_ADDRS)
		return 3;

	*out_addrs = malloc(reply.count * sizeof(**out_addrs));
	if (!*out_addrs)
		return 3;

	memcpy(*out_addrs, reply.addrs, reply.count * sizeof(**out_addrs));
	*out_count = reply.count;

	return 0;
}

#ifdef TCONFIG_IPV6
void kill_switch(_tf_ipt_write ipt_write, _tf_ip6t_write ip6t_write)
#else
void kill_switch(_tf_ipt_write ipt_write)
#endif
{
	FILE *fp = NULL;
	int fqdns_fd, fqdns_write_error = 0;
	struct timeval now;
	unsigned int unit, br, rules_count, kd, type1_added;
	int policy_type, wan_unit, mwan_num, ret, res;
	char *enable, *type, *value, *kswitch;
	char *nv, *nvp, *b, *c, *lan_ip;
	char wan_prefix[] = "wanXX";
	char buf[BUF_SIZE_64], buf2[BUF_SIZE_64], val[BUF_SIZE], wan_if[BUF_SIZE_16];
	static char sip[BUF_SIZE_64];
	size_t n, i, j, dots, count;
	const char *routing_key, *rgw_key, *iface_fmt;
	int resolver_timeout = 500; /* timeout 500 ms */

	/* note: this will be eliminated with a global kill-switch */
	const char* kind[] = {
#ifdef TCONFIG_OPENVPN
	                       "ovpn"
#endif
#if defined(TCONFIG_OPENVPN) && defined(TCONFIG_WIREGUARD)
	                       ,
#endif
#ifdef TCONFIG_WIREGUARD
	                       "wg"
#endif
	};
	n = ASIZE(kind);

	/* Never truncate the live queue while building the restore file */
	if (ks_staged_fqdns[0])
		unlink(ks_staged_fqdns);

	ks_staged_fqdns[0] = '\0';
	ks_staged_ready = ks_any_fqdn = ks_pending_fqdn = ks_post_commit_ok = 0;

	mkdir_if_none(ks_dir);
	snprintf(ks_staged_fqdns, BUF_SIZE_128, "%s/%s.XXXXXX", ks_dir, ks_fqdns_fn);
	fqdns_fd = mkstemp(ks_staged_fqdns);
	if (fqdns_fd >= 0) {
		fp = fdopen(fqdns_fd, "w");
		if (!fp) {
			close(fqdns_fd);
			unlink(ks_staged_fqdns);
		}
	}
	if (!fp) {
		ks_staged_fqdns[0] = '\0';
		logmsg(LOG_ERR, "Kill-Switch: unable to stage FQDN queue");
	}
	else {
		/* Header identifies the firewall generation, preventing stale writes */
		gettimeofday(&now, NULL);
		if (fprintf(fp, "# KS-GEN %ld.%06ld.%ld\n", (long)now.tv_sec, (long)now.tv_usec, (long)getpid()) < 0)
			fqdns_write_error = 1;
	}

	/* proceed routing_val */
	for (i = 0; i < n; i++) {
		kd = (strcmp(kind[i], "wg") == 0 ? 0 : 1);
		routing_key = (kd ? "vpnc%u_routing_val" : "wg%u_routing_val");
		rgw_key =     (kd ? "vpnc%u_rgw"         : "wg%u_rgwr");
		iface_fmt =   (kd ? "tun1%u"             : "wg%u");

		mwan_num = mwan_active_num();

		for (unit = kd; unit <= (kd ? OVPN_CLIENT_MAX : WG_INTERFACE_MAX); ++unit) {
			/* only apply kill switch rules if in PBR mode! */
			if (kd) { /* ovpn */
				if ((atoi(getNVRAMVar(rgw_key, unit)) < VPN_RGW_POLICY) || (strcmp(getNVRAMVar("vpnc%u_if", unit), "tun") != 0)) /* proper policy mode and if: 'tun' */
					continue;
			}
			else { /* wireguard */
				if ((atoi(getNVRAMVar(rgw_key, unit)) < VPN_RGW_POLICY) || (atoi(getNVRAMVar("wg%u_com", unit)) < 3)) /* proper policy mode and in 'External - VPN Provider' */
					continue;
			}

			rules_count = 0;
			nv = strdup(getNVRAMVar(routing_key, unit));
			if (!nv)
				continue;

			logmsg(LOG_INFO, "Kill-Switch: start adding rules for %s%u (if any) ...", (kd ? "openvpn-client" : "wireguard"), unit);

			nvp = nv;
			while ((b = strsep(&nvp, ">")) != NULL) {
				enable = type = value = kswitch = NULL;

				/* enable<type<domain_or_IP<kill_switch> */
				if ((vstrsep(b, "<", &enable, &type, &value, &kswitch)) < 4)
					continue;

				/* check if rule is enabled and kill switch is active and IP/domain is set */
				if ((atoi(enable) != 1) || (atoi(kswitch) != 1) || (*value == '\0'))
					continue;

				policy_type = atoi(type);
				if (strlen(value) >= BUF_SIZE) {
					logmsg(LOG_ERR, "Kill-Switch: routing value too long for %s%u", (kd ? "openvpn-client" : "wireguard"), unit);
					continue;
				}

				/* check all active WANs */
				for (wan_unit = 1; wan_unit <= mwan_num; ++wan_unit) {
					get_wan_prefix(wan_unit, wan_prefix, sizeof(wan_prefix));

					/* Skip administratively disabled WANs, not temporarily down links */
					if (get_wanx_proto(wan_prefix) == WP_DISABLED)
						continue;

					/* Preserve the interface chosen by FreshTomato.
					 * "none" is an intentional marker set by stop_wan_if():
					 * a former pppN may already belong to a DIFFERENT WAN.
					 * Never infer a new pppN from wan_unit here.
					 * The first KS rule (! -o VPN_IF) still rejects non-VPN
					 * egress for a known destination; "-o none" is inert.
					 */
					snprintf(wan_if, sizeof(wan_if), "%s", get_wanface(wan_prefix));
					if (!*wan_if) {
						logmsg(LOG_WARNING, "Kill-Switch: empty WAN interface for %s", wan_prefix);
						continue;
					}

					snprintf(val, BUF_SIZE, "%s", value); /* copy IP/domain to buffer */

					/* "From Source IP" */
					if (policy_type == 1) {
						/* find correct bridge for given IP */
						type1_added = 0;
						for (br = 0; br < BRIDGE_COUNT; br++) {
							/* add only for active LAN */
							lan_ip = bridge_nvram_get(br, "ipaddr", buf, BUF_SIZE_64);
							if (!*lan_ip)
								continue;

							/* get first 3 octets from nvram value (it could be IPv4 range!) */
							dots = 0;
							j = 0;
							for (c = val; *c && *c != '-' && j + 1 < BUF_SIZE_64; ++c) {
								buf[j++] = *c;
								if (*c == '.' && ++dots == 3)
									break;
							}
							buf[j] = '\0';

							/* get first 3 octets from LAN IP */
							snprintf(buf2, BUF_SIZE_64, "%s", lan_ip);
							if ((c = strrchr(buf2, '.')))
								*(c + 1) = 0;

							/* only add this IPv4 or IPv4/mask or IPv4 range for the appropriate LAN (ie. 192.168.1) */
							if (strcmp(buf, buf2) == 0) {
								memset(sip, 0, BUF_SIZE_64); /* reset */

								/* check IP or IP range and prepare mask (if needed, for IP) */
								ret = check_string(val, sip, BUF_SIZE_64);
								if (ret != 0) { /* only IPv4 or IPv4 range */
									if (ret == 2) /* IP range */
										snprintf(buf2, BUF_SIZE_64, "-m iprange --src-range %s", sip);
									else
										snprintf(buf2, BUF_SIZE_64, "-s %s", sip);

									snprintf(buf, BUF_SIZE_64, "br%u", br); /* copy brX to buffer */
									logmsg(LOG_INFO, "Kill-Switch: type: %d - add '%s' [%s]", policy_type, sip, wan_if);

									ipt_write("-I FORWARD %s -i %s -o %s -j REJECT --reject-with icmp-port-unreachable\n", buf2, buf, wan_if); /* sip! */
									type1_added = 1;
								}
							}
						}
						if (type1_added == 1)
							rules_count++;
					}

					/* "To Destination IP" (2) / "To Domain" (3) */
					else if ((policy_type == 2) || (policy_type == 3)) {
						snprintf(buf, BUF_SIZE_64, iface_fmt, unit); /* find the VPN IF */

						memset(sip, 0, BUF_SIZE_64); /* reset */
						ret = check_string(val, sip, BUF_SIZE_64);

						/* it's FQDN, so no 'sip' */
						if (!ret) {
							/* set the flag that type 3 is present */
							ks_any_fqdn = 1;

							/* warn about problem with FQDN file */
							if (!fp)
								logmsg(LOG_WARNING, "Kill-Switch: cannot open FQDN file for writing. IP of domain '%s' will not be refreshed periodically", val);

							/* resolve FQDN */
							ip_addr *addrs = NULL;
							count = 0;
							res = resolve_fqdn(val, &addrs, &count, resolver_timeout);
							if (res != 0) {
								logmsg(LOG_WARNING, "Kill-Switch: type: %d - can't resolve '%s' (%s) [%s]", policy_type, val, (res == 1 ? "DNS timeout" : res == 2 ? "DNS error" : "resolve_fqdn() error"), wan_if);
								/* set the flag that an error occurred */
								ks_pending_fqdn = 1;

								/* add FQDN, VPN IF, WAN IF and FLAG to file */
								if (fp && fprintf(fp, "%s %s %s 1\n", val, buf, wan_if) < 0) /* FLAG=1: add domain (only for add mode) */
									fqdns_write_error = 1;

								continue;
							}
							else {
								/* add FQDN, VPN IF, WAN IF and FLAG to file */
								if (fp && fprintf(fp, "%s %s %s 0\n", val, buf, wan_if) < 0) /* FLAG=0: omit domain (only for add mode) */
									fqdns_write_error = 1;
							}

							/* OK to add */
							logmsg(LOG_INFO, "Kill-Switch: type: %d - add '%s' [%s]", policy_type, val, wan_if);

							/* add every resolved IP */
							for (j = 0; j < count; j++) {
								if (addrs[j].family == AF_INET) {
									ipt_write("-I FORWARD -d %s/32 ! -o %s -j REJECT --reject-with icmp-port-unreachable\n", addrs[j].addr, buf); /* /32 because we have single IP here */
									ipt_write("-I FORWARD -d %s/32 -o %s -j REJECT --reject-with icmp-port-unreachable\n", addrs[j].addr, wan_if);
								}
#ifdef TCONFIG_IPV6
								else if (ipv6_enabled() && addrs[j].family == AF_INET6) {
									ip6t_write("-I FORWARD -d %s/128 ! -o %s -j REJECT --reject-with icmp6-port-unreachable\n", addrs[j].addr, buf); /* /128 because we have single IP here */
									ip6t_write("-I FORWARD -d %s/128 -o %s -j REJECT --reject-with icmp6-port-unreachable\n", addrs[j].addr, wan_if);
								}
#endif
							}
							free(addrs);
							rules_count++;
						}
						/* it's IPv4 already inspected/prepared by check_string() */
						else if (ret == 1) {
							logmsg(LOG_INFO, "Kill-Switch: type: %d - add '%s' [%s]", policy_type, sip, wan_if);

							ipt_write("-I FORWARD -d %s ! -o %s -j REJECT --reject-with icmp-port-unreachable\n", sip, buf); /* sip! */
							ipt_write("-I FORWARD -d %s -o %s -j REJECT --reject-with icmp-port-unreachable\n", sip, wan_if);
							rules_count++;
						}
					}
				}
			}
			if (nv)
				free(nv);

			if (rules_count > 0)
				logmsg(LOG_INFO, "Kill-Switch: added %u rules to firewall for %s%u", rules_count, (kd ? "openvpn-client" : "wireguard"), unit);
		}
	}
	/* The snapshot is still private. Publication happens after restore */
	if (fp) {
		if (ferror(fp))
			fqdns_write_error = 1;
		if (fclose(fp) != 0)
			fqdns_write_error = 1;
		if (fqdns_write_error) {
			unlink(ks_staged_fqdns);
			ks_staged_fqdns[0] = '\0';
			logmsg(LOG_ERR, "Kill-Switch: error writing FQDN snapshot");
		}
		else
			ks_staged_ready = 1;
	}

}

/*
 * Flip every generated "0" to "1" if any restore failed.
 * Input lines are generated by kill_switch(), not supplied by users.
 */
static int ks_force_pending_on_failed_restore(const char *path)
{
	FILE *fp;
	char line[512];
	long off;
	size_t len;
	int ok = 1;

	fp = fopen(path, "r+");
	if (!fp)
		return 0;

	while (1) {
		off = ftell(fp);
		if (off < 0) {
			ok = 0;
			break;
		}
		if (!fgets(line, sizeof(line), fp))
			break;

		len = strlen(line);
		if (len == 0 || line[len - 1] != '\n') {
			ok = 0;
			break;
		}
		if (line[0] == '#')
			continue;

		if (len < 3 || (line[len - 2] != '0' && line[len - 2] != '1')) {
			ok = 0;
			break;
		}
		if (line[len - 2] == '0') {
			if (fseek(fp, off + (long)len - 2, SEEK_SET) != 0 || fputc('1', fp) == EOF || fseek(fp, off + (long)len, SEEK_SET) != 0) {
				ok = 0;
				break;
			}
		}
	}
	if (ferror(fp))
		ok = 0;
	if (fclose(fp) != 0)
		ok = 0;

	return ok;
}

void kill_switch_discard_staged(void)
{
	if (ks_staged_fqdns[0])
		unlink(ks_staged_fqdns);

	ks_staged_fqdns[0] = '\0';
	ks_staged_ready = ks_post_commit_ok = 0;
}

/* Called only after IPv4/IPv6 restore attempts, while holding firewall lock */
void kill_switch_commit(int restore_ok)
{
	char final_path[BUF_SIZE_128];

	ks_post_commit_ok = 0;
	if (!ks_staged_ready) {
		logmsg(LOG_ERR, "Kill-Switch: FQDN snapshot not available; keeping previous queue");
		return;
	}

	if (!restore_ok && ks_any_fqdn) {
		/* The kernel may not contain rules generated from successful DNS */
		if (!ks_force_pending_on_failed_restore(ks_staged_fqdns)) {
			logmsg(LOG_ERR, "Kill-Switch: cannot mark all FQDNs pending after restore failure");
			kill_switch_discard_staged();
			return;
		}
		ks_pending_fqdn = 1;
	}

	snprintf(final_path, BUF_SIZE_128, "%s/%s", ks_dir, ks_fqdns_fn);
	if (rename(ks_staged_fqdns, final_path) != 0) {
		logmsg(LOG_ERR, "Kill-Switch: cannot publish %s: %s", final_path, strerror(errno));
		kill_switch_discard_staged();
		return;
	}

	ks_staged_fqdns[0] = '\0';
	ks_staged_ready = 0;
	ks_post_commit_ok = 1;
}

/* Called after firewall guard release: no sleep and no early helper spawn */
void kill_switch_activate(void)
{
	if (!ks_post_commit_ok)
		return;

	if (!ks_any_fqdn) {
		eval("cru", "d", "kscheck");
		killall("ks_helper.sh", SIGTERM);
		return;
	}

	eval("cru", "a", "kscheck", "12 */2 * * * ks_helper.sh update");
	if (ks_pending_fqdn) {
		logmsg(LOG_WARNING, "Kill-Switch: pending FQDNs, starting repair helper");
		xstart("ks_helper.sh", "add");
	}
}

void run_vpn_firewall_scripts(const char *kind)
{
	DIR *dir;
	struct stat fs;
	struct dirent *file;
	char *fa;
	char buf[BUF_SIZE_64];

	if (chdir((strcmp(kind, "wg") == 0 ? WG_FW_DIR : OVPN_FW_DIR)))
		return;

	dir = opendir((strcmp(kind, "wg") == 0 ? WG_FW_DIR : OVPN_FW_DIR));

	logmsg(LOG_DEBUG, "*** %s: beginning all firewall scripts...", __FUNCTION__);

	while ((file = readdir(dir)) != NULL) {
		fa = file->d_name;

		if ((fa[0] == '.') || (strcmp(fa, (strcmp(kind, "wg") == 0 ? WG_DIR_DEL_SCRIPT : OVPN_DEL_SCRIPT)) == 0))
			continue;

		snprintf(buf, BUF_SIZE_64, "%s/", (strcmp(kind, "wg") == 0 ? WG_FW_DIR : OVPN_FW_DIR));
		strlcat(buf, fa, BUF_SIZE_64);

		/* check exe permission (in case vpnrouting.sh is still working on routing file) */
		stat(buf, &fs);
		if (fs.st_mode & S_IXUSR) {
			/* first remove existing firewall rule(s) */
			run_del_firewall_script(buf, (strcmp(kind, "wg") == 0 ? WG_DIR_DEL_SCRIPT : OVPN_DIR_DEL_SCRIPT));

			/* then (re-)add firewall rule(s) */
			logmsg(LOG_DEBUG, "*** %s: running firewall script: %s", __FUNCTION__, buf);
			eval(buf);
			fix_chain_in_drop();
		}
		else
			logmsg(LOG_DEBUG, "*** %s: skipping firewall script (not executable): %s", __FUNCTION__, buf);
	}
	logmsg(LOG_DEBUG, "*** %s: done with all firewall scripts...", __FUNCTION__);

	closedir(dir);
}
#endif /* TCONFIG_OPENVPN || TCONFIG_WIREGUARD */

typedef struct {
	const char *name;
	int (*main)(int argc, char *argv[]);
} applets_t;

static const applets_t applets[] = {
#ifndef TOMATO64
#ifdef TCONFIG_BCMARM
	{ "preinit",			init_main			},
#endif
#endif /* TOMATO64 */
	{ "init",			init_main			},
	{ "console",			console_main			},
	{ "rc",				rc_main				},
	{ "ip-up",			ipup_main			},
	{ "ip-down",			ipdown_main			},
	{ "ip-pre-up",			ippreup_main			},
#ifdef TCONFIG_IPV6
	{ "ipv6-up",			ip6up_main			},
	{ "ipv6-down",			ip6down_main			},
#endif
#ifdef TCONFIG_PPTPD
	{ "pptpc_ip-up",		pptpc_ipup_main			},
	{ "pptpc_ip-down",		pptpc_ipdown_main		},
#endif
	{ "ppp_event",			pppevent_main			},
	{ "hotplug",			hotplug_main			},
	{ "redial",			redial_main			},
	{ "wanlink",			wanlink_main			},
	{ "mwanroute",			mwan_route_main			},
	{ "listen",			listen_main			},
	{ "service",			service_main			},
	{ "sched",			sched_main			},
#ifndef TOMATO64
#ifdef TCONFIG_BCMARM
	{ "mtd-write",			mtd_write_main_old		},
	{ "mtd-erase",			mtd_unlock_erase_main_old	},
	{ "mtd-unlock",			mtd_unlock_erase_main_old	},
#else
	{ "mtd-write",			mtd_write_main			},
	{ "mtd-erase",			mtd_unlock_erase_main		},
	{ "mtd-unlock",			mtd_unlock_erase_main		},
#endif
	{ "buttons",			buttons_main			},
#ifdef TCONFIG_RTNPLUS
	{ "blink",			blink_main			},
	{ "blink_br",			blink_br_main			},
#endif
#endif /* TOMATO64 */
#ifdef TCONFIG_FANCTRL
	{ "phy_tempsense",		phy_tempsense_main		},
#endif
	{ "rcheck",			rcheck_main			},
#ifdef TOMATO64
	{ "arpbind",			arpbind_main			},
#endif /* TOMATO64 */
#ifdef TOMATO64
	{ "dhcpc-carrier",		dhcpc_carrier_main		},
#endif /* TOMATO64 */
	{ "dhcpc-event",		dhcpc_event_main		},
	{ "dhcpc-release",		dhcpc_release_main		},
	{ "dhcpc-renew",		dhcpc_renew_main		},
	{ "dhcpc-event-lan",		dhcpc_lan_main			},
#ifdef TCONFIG_IPV6
	{ "dhcp6c-state",		dhcp6c_state_main		},
#endif
#if !defined(TOMATO64) || defined(TOMATO64_BCM53XX)
	{ "radio",			radio_main			},
#endif /* !TOMATO64 || TOMATO64_BCM53XX */
	{ "led",			led_main			},
	{ "halt",			reboothalt_main			},
	{ "reboot",			reboothalt_main			},
#ifdef TOMATO64_X86_64
	{ "fast-reboot",		fastreboot_main			},
#endif /* TOMATO64_X86_64 */
	{ "gpio",			gpio_main			},
#if !defined(TOMATO64) || defined(TOMATO64_BCM53XX)
	{ "wldist",			wldist_main			},
#endif /* !TOMATO64 || TOMATO64_BCM53XX */
#ifdef TCONFIG_CIFS
	{ "mount-cifs",			mount_cifs_main			},
#endif
#ifdef TCONFIG_DDNS
	{ "ddns-update",		ddns_update_main		},
#endif
#ifdef DEBUG_RCTEST
	{ "rctest",			rctest_main			},
#endif
	{ "ntpd_synced",		ntpd_synced_main		},
	{ "ntpd_restart",		ntpd_restart_main		},
#ifdef TOMATO64
	{ "quota_tick",			quota_tick_main			},
#ifdef TCONFIG_DOCKER
	{ "dockerctl",			dockerctl_main			},
#endif /* TCONFIG_DOCKER */
#endif /* TOMATO64 */
#ifdef TCONFIG_ROAM
	{ "roamast",			roam_assistant_main		},
#endif
	{NULL, NULL}
};

#ifndef TOMATO64
#ifdef TCONFIG_BCMARM
void erase_nvram(void)
{
	eval("mtd-erase2", "nvram");
}
#endif
#else /* TOMATO64 */
int erase_nvram(void)
{
	return (nvram_clear() == 1) ? 0 : 1;	/* nvram_clear() returns E_SUCCESS == 1 */
}
#endif /* TOMATO64 */

int main(int argc, char **argv)
{
	char *base;
	int f;

	/*
	 * Make sure std* are valid since several functions attempt to close these
	 * handles. If nvram_*() runs first, nvram=0, nvram gets closed
	*/
	if ((f = open("/dev/null", O_RDWR)) < 3) {
		dup(f);
		dup(f);
	}
	else
		close(f);

	base = strrchr(argv[0], '/');
	base = base ? base + 1 : argv[0];

	if (strcmp(base, "rc") == 0) {
		if (argc < 2)
			return 1;
		if (strcmp(argv[1], "start") == 0)
			return kill(1, SIGUSR2);
		if (strcmp(argv[1], "stop") == 0)
			return kill(1, SIGINT);
		if (strcmp(argv[1], "restart") == 0)
			return kill(1, SIGHUP);

		++argv;
		--argc;
		base = argv[0];
	}

#ifdef DEBUG_NOISY
	if (nvram_match("debug_logrc", "1")) {
		int i;

		cprintf("[rc %d] ", getpid());
		for (i = 0; i < argc; ++i) {
			cprintf("%s ", argv[i]);
		}
		cprintf("\n");

	}

	if (nvram_match("debug_ovrc", "1")) {
		char tmp[BUF_SIZE];
		char *a[32];

		realpath(argv[0], tmp);
		if ((strncmp(tmp, "/tmp/", 5) != 0) && (argc < 32)) {
			snprintf(tmp, BUF_SIZE, "%s%s", "/tmp/", base);
			if (f_exists(tmp)) {
				cprintf("[rc] override: %s\n", tmp);
				memcpy(a, argv, argc * sizeof(a[0]));
				a[argc] = 0;
				a[0] = tmp;
				execvp(tmp, a);
				exit(0);
			}
		}
	}
#endif /* DEBUG_NOISY */

	const applets_t *a;
	for (a = applets; a->name; ++a) {
		if (strcmp(base, a->name) == 0) {
			openlog(base, LOG_PID, LOG_USER);
			return a->main(argc, argv);
		}
	}

#ifndef TOMATO64
#ifdef TCONFIG_BCMARM
	if (!strcmp(base, "nvram_erase")) {
		erase_nvram();
		return 0;
	}
	/* mtd-erase2 [device] */
	else if (!strcmp(base, "mtd-erase2")) {
		if (argv[1] && ((!strcmp(argv[1], "boot")) ||
				(!strcmp(argv[1], "linux")) ||
				(!strcmp(argv[1], "linux2")) ||
				(!strcmp(argv[1], "rootfs")) ||
				(!strcmp(argv[1], "rootfs2")) ||
				(!strcmp(argv[1], "brcmnand")) ||
				(!strcmp(argv[1], "nvram")) ||
				(!strcmp(argv[1], "crash")))) {
			return mtd_erase(argv[1]);
		}
		else {
			fprintf(stderr, "usage: mtd-erase2 [device]\n");
			return EINVAL;
		}
	}
	/* mtd-write2 [-c|-e] [path] [device] */
	else if (!strcmp(base, "mtd-write2")) {
		if ((argc >= 2) && (strcmp(argv[1], "-c") == 0)) {
			if (argc >= 4)
				return mtd_check_image(argv[2], argv[3]);
		}
		else if ((argc >= 2) && (strcmp(argv[1], "-e") == 0)) {
			if (argc >= 4) {
				int ret = mtd_write(argv[2], argv[3]);

				if (ret == 0) {
					ret = mtd_erase("nvram");
					if (ret != 0)
						fprintf(stderr, "mtd-write2: firmware flashed, but NVRAM erase failed (%d)\n", ret);
				}
				return ret;
			}
		}
		else if (argc >= 3)
			return mtd_write(argv[1], argv[2]);

		fprintf(stderr, "usage: mtd-write2 [-c|-e] [path] [device]\n");
		return EINVAL;
	}
#endif
#else /* TOMATO64 */
	/* the applet `nvram erase` execs */
	if (!strcmp(base, "nvram_erase"))
		return erase_nvram();
#endif /* TOMATO64 */

	printf("Unknown applet: %s\n", base);
	return 0;
}
