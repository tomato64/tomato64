/*
 *
 * Copyright 2003-2005, CyberTAN Inc.  All Rights Reserved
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


#include "rc.h"

#include <stdarg.h>
#include <arpa/inet.h>
#include <sys/file.h>


static int web_lanport;
static unsigned int mwan_count;
static int wanup[MWAN_MAX];
wanface_list_t wanfaces[MWAN_MAX];

char lanaddr[BRIDGE_COUNT][32];
char lanmask[BRIDGE_COUNT][32];
char lanface[BRIDGE_COUNT][IFNAMSIZ + 1];
#ifdef TCONFIG_IPV6
char wan6face[IFNAMSIZ + 1];
#endif

#ifdef TCONFIG_DMZ
char dmz_ifname[IFNAMSIZ + 1];
#endif
static int can_enable_fastnat;

#ifdef DEBUG_IPTFILE
static int debug_only = 0;
#endif

int ipv6_enabled;
static int remotemanage;

const char chain_wan_prerouting[] = "WANPREROUTING";
const char ipt_fname[] = "/etc/iptables";
FILE *ipt_file;

#ifdef TCONFIG_IPV6
const char ip6t_fname[] = "/etc/ip6tables";
FILE *ip6t_file;

/* RFC-4890, sec. 4.3.1 */
const int allowed_icmpv6[] = { 1, 2, 3, 4, 128, 129 };
#endif

static const char *fastnat_run_dir = "/var/run/fastnat";


static int is_anywanup(void)
{
	unsigned int j, ret = 0;

	for (j = 1; j <= mwan_count; j++) {
		if (wanup[j - 1])
			ret = 1;
	}

	return ret;
}

#ifdef TCONFIG_BCMARM
void ip2class(char *lan_ip, char *netmask, char *buf, const size_t buf_sz)
{
	unsigned int val, ip;
	struct in_addr in;
	int i = 0;

	val = (unsigned int)inet_addr(netmask);
	ip = (unsigned int)inet_addr(lan_ip);

	in.s_addr = ip & val;

	for (val = ntohl(val); val; i++)
		val <<= 1;

	snprintf(buf, buf_sz, "%s/%d", inet_ntoa(in), i);
}
#endif

void allow_fastnat(const char *service, int allow)
{
	char p[64];

	snprintf(p, sizeof(p), "%s/%s", fastnat_run_dir, service);
	if (allow)
		unlink(p);
	else {
		mkdir_if_none(fastnat_run_dir);
		f_write_string(p, "", 0, 0);
	}
}

static inline int fastnat_allowed(void)
{
	DIR *dir;
	struct dirent *dp;
	int enabled;

	enabled = !nvram_get_int("qos_enable") && !nvram_get_int("fastnat_disable");

	if (enabled && (dir = opendir(fastnat_run_dir))) {
		while ((dp = readdir(dir))) {
			if ((strcmp(dp->d_name, ".") == 0) || (strcmp(dp->d_name, "..") == 0))
				continue;

			enabled = 0;
			break;
		}
		closedir(dir);
	}

	return (enabled);
}

void try_enabling_fastnat(void)
{
	f_write_procsysnet("ipv4/netfilter/ip_conntrack_fastnat", (fastnat_allowed() ? "1" : "0"));
}

void enable_ip_forward(void)
{
	f_write_procsysnet("ipv4/ip_forward", "1");
#ifdef TOMATO64
	system("sysctl -p -q");
#endif /* TOMATO64 */
}

void enable_blackhole_detection(void)
{
	int enabled;

	enabled = nvram_get_int("fw_blackhole");
	f_write_procsysnet("ipv4/tcp_mtu_probing", (enabled ? "1" : "0"));
	f_write_procsysnet("ipv4/tcp_base_mss", (enabled ? "1024" : "512"));
}

#ifdef TCONFIG_DMZ
static int dmz_dst(char *s, const size_t buf_sz)
{
	struct in_addr ia;
	char *p;

	if (!nvram_get_int("dmz_enable"))
		return 0;

	p = nvram_safe_get("dmz_ipaddr");

	/* check for valid IP */
	if (inet_pton(AF_INET, p, &ia) <= 0)
		return 0;

	if (s)
		strlcpy(s, p, buf_sz);

	return 1;
}

static int dmz_remote_access(void)
{
	return nvram_get_int("dmz_enable") && nvram_get_int("dmz_ra");
}
#endif /* TCONFIG_DMZ */

void ipt_log_unresolved(const char *addr, const char *addrtype, const char *categ, const char *name)
{
	char *pre, *post;

	pre = (name && *name) ? " for \"" : "";
	post = (name && *name) ? "\"" : "";

	syslog(LOG_WARNING, "firewall: %s: not using %s%s%s%s (could not resolve as valid %s address)", categ, addr, pre, (name) ? : "", post, (addrtype) ? : "IP");
}

int ipt_addr(char *addr, int maxlen, const char *s, const char *dir, int af, int strict, const char *categ, const char *name)
{
	char p[INET6_ADDRSTRLEN * 2];
	const char *addrtype;
	int r = 0;

	if ((s) && (*s) && (*dir)) {
		if (sscanf(s, "%91[0-9.]-%91[0-9.]", p, p) == 2) {
			snprintf(addr, maxlen, "-m iprange --%s-range %s", dir, s);
			r = IPT_V4;
		}
#ifdef TCONFIG_IPV6
		else if (sscanf(s, "%91[0-9A-Fa-f:]-%91[0-9A-Fa-f:]", p, p) == 2) {
			snprintf(addr, maxlen, "-m iprange --%s-range %s", dir, s);
			r = IPT_V6;
		}
#endif
		else {
			snprintf(addr, maxlen, "-%c %s", dir[0], s);
			if (sscanf(s, "%91[^/]/", p)) {
#ifdef TCONFIG_IPV6
				r = host_addrtypes(p, strict ? af : (IPT_V4 | IPT_V6));
#else
				r = host_addrtypes(p, IPT_V4);
#endif
			}
		}
	}
	else {
		*addr = 0;
		r = (IPT_V4 | IPT_V6);
	}

	if (((r == 0) || (strict && ((r & af) != af))) && (categ && *categ)) {
		addrtype = (af & IPT_V4 & ~r) ? "IPv4" : ((af & IPT_V6 & ~r) ? "IPv6" : NULL);
		ipt_log_unresolved(s, addrtype, categ, name);
	}

	return (r & af);
}

void ipt_write(const char *format, ...)
{
	va_list args;

	va_start(args, format);
	vfprintf(ipt_file, format, args);
	va_end(args);
}

#ifdef TCONFIG_IPV6
void ip6t_write(const char *format, ...)
{
	va_list args;

	va_start(args, format);
	vfprintf(ip6t_file, format, args);
	va_end(args);
}
#endif

static void foreach_wan_input(int wanXup, wanface_list_t wanXfaces)
{
	unsigned int br;
	int i;

	if ((nvram_get_int("nf_loopback") != 0) && (wanXup)) {
		for (i = 0; i < wanXfaces.count; ++i) {
			if (*(wanXfaces.iface[i].name)) {
				for (br = 0; br < BRIDGE_COUNT; br++) {
					if ((strcmp(lanface[br], "") != 0) || (br == 0)) {
						ipt_write("-A INPUT -i %s -d %s -j DROP\n", lanface[br], wanXfaces.iface[i].ip);
					}
				}
			}
		}
	}
}

static void foreach_wan_nat(int wanXup, wanface_list_t wanXfaces, char *p)
{
	int i;

	for (i = 0; i < wanXfaces.count; ++i) {
		if (*(wanXfaces.iface[i].name)) {
#if defined(TOMATO64) && defined(TCONFIG_FULLCONENAT)
			/* ne_snat == 2: full cone NAT (xt_FULLCONENAT), a drop-in
			 * replacement for MASQUERADE. Only UDP gets RFC3489 full-cone
			 * behaviour; other protocols are handled like MASQUERADE. */
			if (wanXup && (nvram_get_int("ne_snat") == 2)) {
				ipt_write("-A POSTROUTING %s -o %s -j FULLCONENAT\n", p, wanXfaces.iface[i].name);
				continue;
			}
#endif /* TOMATO64 && TCONFIG_FULLCONENAT */
			if ((!wanXup) || (nvram_get_int("ne_snat") != 1))
				ipt_write("-A POSTROUTING %s -o %s -j MASQUERADE\n", p, wanXfaces.iface[i].name);
			else
				ipt_write("-A POSTROUTING %s -o %s -j SNAT --to-source %s\n", p, wanXfaces.iface[i].name, wanXfaces.iface[i].ip);
		}
	}
}

int ipt_dscp(const char *v, char *opt, const size_t buf_sz)
{
	unsigned int n;

	if (*v == 0) {
		*opt = 0;
		return 0;
	}

	n = strtoul(v, NULL, 0);
	if (n > 63)
		n = 63;

	snprintf(opt, buf_sz, " -m dscp --dscp 0x%02X", n);

	modprobe("xt_dscp");

	return 1;
}

#ifndef TOMATO64
int ipt_ipp2p(const char *v, char *opt, const size_t buf_sz)
{
	int n = atoi(v);

	if (n == 0) {
		*opt = 0;
		return 0;
	}

	strlcpy(opt, " -m ipp2p ", buf_sz);
	if ((n & 0xFFF) == 0xFFF)
		strlcat(opt, "--ipp2p", buf_sz);
	else {
		/* x12 */
		if (n & 0x0001) strlcat(opt, "--apple ", buf_sz);
		if (n & 0x0002) strlcat(opt, "--ares ", buf_sz);
		if (n & 0x0004) strlcat(opt, "--bit ", buf_sz);
		if (n & 0x0008) strlcat(opt, "--dc ", buf_sz);
		if (n & 0x0010) strlcat(opt, "--edk ", buf_sz);
		if (n & 0x0020) strlcat(opt, "--gnu ", buf_sz);
		if (n & 0x0040) strlcat(opt, "--kazaa ", buf_sz);
		if (n & 0x0080) strlcat(opt, "--mute ", buf_sz);
		if (n & 0x0100) strlcat(opt, "--soul ", buf_sz);
		if (n & 0x0200) strlcat(opt, "--waste ", buf_sz);
		if (n & 0x0400) strlcat(opt, "--winmx ", buf_sz);
		if (n & 0x0800) strlcat(opt, "--xdcc ", buf_sz);
		if (n & 0x1000) strlcat(opt, "--pp ", buf_sz);
		if (n & 0x2000) strlcat(opt, "--xunlei ", buf_sz);
	}

	modprobe("ipt_ipp2p");
	return 1;
}

#ifdef TCONFIG_L7
char **layer7_in;

/* This L7 matches inbound traffic, caches the results, then the L7 outbound
 * should read the cached result and set the appropriate marks
 */
static void ipt_layer7_inbound(void)
{
	int en, i;
	unsigned int j;
	char **p;

	if (!layer7_in) return;

	en = nvram_match("nf_l7in", "1");
	if (en) {
		ipt_write(":L7in - [0:0]\n");

		for (j = 1; j <= mwan_count; j++) {
			if (wanup[j - 1]) {
				for (i = 0; i < wanfaces[j - 1].count; ++i) {
					if (*(wanfaces[j - 1].iface[i].name))
						ipt_write("-A FORWARD -i %s -j L7in\n", wanfaces[j - 1].iface[i].name);
				}
			}
		}
	}

	p = layer7_in;
	while (*p) {
		if (en) {
			ipt_write("-A L7in %s -j RETURN\n", *p);
			can_enable_fastnat = 0;
		}
		free(*p);
		++p;
	}
	free(layer7_in);
	layer7_in = NULL;
}

int ipt_layer7(const char *v, char *opt, const size_t buf_sz)
{
	char s[128];
	char *path;

	*opt = 0;
	if (*v == 0)
		return 0;

	if (strlen(v) > 32)
		return -1;

	path = "/etc/l7-extra";
	snprintf(s, sizeof(s), "%s/%s.pat", path, v);
	if (!f_exists(s)) {
		path = "/etc/l7-protocols";
		snprintf(s, sizeof(s), "%s/%s.pat", path, v);
		if (!f_exists(s)) {
			syslog(LOG_ERR, "L7 %s was not found", v);
			return -1;
		}
	}

	snprintf(opt, buf_sz, " -m layer7 --l7dir %s --l7proto %s", path, v);

	if (nvram_match("nf_l7in", "1")) {
		if (!layer7_in)
			layer7_in = calloc(51, sizeof(char *));

		if (layer7_in) {
			char **p;

			p = layer7_in;
			while (*p) {
				if (strcmp(*p, opt) == 0)
					return 1;

				++p;
			}
			if (p < layer7_in + 50)
				*p = strdup(opt);
		}
	}

	modprobe("xt_layer7");

	return 1;
}
#endif /* TCONFIG_L7 */
#endif /* TOMATO64 */

#ifdef TOMATO64

char **ndpi_in;

/* This nDPI matches inbound traffic, caches the results, then the nDPI outbound
 * should read the cached result and set the appropriate marks
 */
static void ipt_ndpi_inbound(void)
{
	int en, i, j;
	char **p;

	if (!ndpi_in) return;

	en = nvram_match("nf_ndpi_in", "1");
	if (en) {
		ipt_write(":nDPIin - [0:0]\n");

		for (j = 1; j <= MWAN_MAX; j++) {
			if (wanup[j - 1]) {
				for (i = 0; i < wanfaces[j - 1].count; ++i) {
					if (*(wanfaces[j - 1].iface[i].name))
						ipt_write("-A FORWARD -i %s -j nDPIin\n", wanfaces[j - 1].iface[i].name);
				}
			}
		}
	}

	p = ndpi_in;
	while (*p) {
		if (en) {
			ipt_write("-A nDPIin %s -j RETURN\n", *p);
			can_enable_fastnat = 0;
			}
		free(*p);
		++p;
	}
	free(ndpi_in);
	ndpi_in = NULL;
}

int ipt_ndpi(const char *v, char *opt, const size_t buf_sz)
{
	char bad[32];

	*opt = 0;
	if (*v == 0)
		return 0;

	/* the protocol table only exists once the module is loaded */
	modprobe("xt_ndpi");

	if (!ndpi_proto_list_valid(v, bad, sizeof(bad))) {
		syslog(LOG_ERR, "nDPI %s was not found", bad);
		return -1;
	}

	snprintf(opt, buf_sz, " -m ndpi --proto %s", v);

	if (nvram_match("nf_ndpi_in", "1")) {
		if (!ndpi_in)
			ndpi_in = calloc(51, sizeof(char *));

		if (ndpi_in) {
			char **p;

			p = ndpi_in;
			while (*p) {
				if (strcmp(*p, opt) == 0)
					return 1;

				++p;
			}
			if (p < ndpi_in + 50)
				*p = strdup(opt);
		}
	}

	return 1;
}

/*
 * Narrow an nDPI match to a server name.
 *
 * nDPI records the host of a flow from wherever the protocol carries it - the
 * TLS SNI, the QUIC server name, the HTTP Host header - so this reaches
 * encrypted traffic that the web match, which only ever saw plaintext HTTP,
 * never could. The kernel side lowercases both sides and takes a substring,
 * so "example.com" also covers www.example.com; a value wrapped in slashes is
 * a regexp instead.
 *
 * xt_ndpi requires --host to accompany a protocol match rather than stand on
 * its own, so opt must already hold one and the host only narrows it.
 *
 * The value reaches here from the GUI and is written straight into the
 * iptables-restore stream, so it is held to what a host name or a regexp
 * needs: no whitespace or quoting for the restore parser to act on, no
 * backslash for it to eat, and none of the separators the rule itself is
 * built from. Returns 1 when opt was narrowed, 0 when it was left alone.
 */
int ipt_ndpi_host(const char *v, char *opt, const size_t buf_sz)
{
	const char *p;
	size_t len;

	if ((*v == 0) || (*opt == 0))
		return 0;

	len = strlen(v);
	if (len >= NDPI_HOSTNAME_MAX) {
		syslog(LOG_ERR, "nDPI host %s is longer than %d characters", v, NDPI_HOSTNAME_MAX - 1);
		return 0;
	}

	for (p = v; *p; ++p) {
		if ((*p <= ' ') || (*p > '~') ||
		    (*p == '"') || (*p == '\'') || (*p == '\\') ||
		    (*p == '<') || (*p == '>') || (*p == '|')) {
			syslog(LOG_ERR, "nDPI host %s contains an unusable character", v);
			return 0;
		}
	}

	len = strlen(opt);
	if (snprintf(opt + len, buf_sz - len, " --host %s", v) >= (int)(buf_sz - len)) {
		opt[len] = 0; /* a truncated rule is one iptables-restore would refuse */
		return 0;
	}

	return 1;
}

/*
 * The protocols that carry a server name, as far as the running nDPI knows them.
 *
 * A protocol that was renamed by a library bump, or built out of it, is left out
 * rather than taking the whole list down with it - the same hazard the protocol
 * table exists to absorb. Returns 1 when out holds at least one protocol.
 */
static int ndpi_host_protocols(char *out, const size_t out_sz)
{
	char list[64];
	char *rest, *name;
	size_t n = 0;

	strlcpy(list, NDPI_HOST_PROTOCOLS, sizeof(list));

	*out = 0;
	rest = list;
	while (((name = strsep(&rest, ",")) != NULL) && (n < out_sz)) {
		if (ndpi_proto_dissector(name) != 1)
			continue;

		n += snprintf(out + n, out_sz - n, "%s%s", n ? "," : "", name);
	}

	return (*out != 0);
}

/*
 * Build the companion match that covers a flow while nDPI is still working it out.
 *
 * xt_ndpi only matches once the flow has been classified, which takes the
 * first few packets of it. That is harmless when the verdict is DROP, since
 * the flow is cut as soon as the protocol is known, but it deadlocks the
 * opposite verdict: the first packet of a permitted flow is not classified
 * yet, so it misses the RETURN rule, the fall through drops it, and the
 * packets nDPI needed in order to classify it never arrive.
 *
 * --inprogress matches while detection is still running and stops matching as
 * soon as the dissectors exclude the protocol, so a permitted flow is let
 * through until nDPI can either confirm it, when the --proto rule takes over,
 * or rule it out, when the fall through drops it after all.
 *
 * Only for protocols with a dissector: libxt_ndpi.so refuses the option for
 * any other, and iptables-restore is all or nothing. Protocols that are known
 * by port or address instead are classified from their first packet, so they
 * never deadlock and have nothing to gain here.
 *
 * The value itself is validated, and the module loaded, by ipt_ndpi(), which
 * is called for the same rule first. Returns 1 when opt was built, 0 when the
 * rule has to do without it.
 */
int ipt_ndpi_inprogress(const char *v, char *opt, const size_t buf_sz)
{
	char bad[32];
	char hostprotos[64];

	*opt = 0;
	if (*v == 0)
		return 0;

	/* "all" cannot be handed to --inprogress: it sweeps in the protocols that
	 * have no dissector, which the option refuses. A rule matching every
	 * protocol is one written for its server name, and a server name only ever
	 * comes from a protocol that carries one, so those stand in for it here.
	 */
	if (strcmp(v, "all") == 0) {
		if (!ndpi_host_protocols(hostprotos, sizeof(hostprotos))) {
			syslog(LOG_ERR, "nDPI knows none of %s, allowed without --inprogress", NDPI_HOST_PROTOCOLS);
			return 0;
		}
		v = hostprotos;
	}

	if (!ndpi_proto_list_dissector(v, bad, sizeof(bad))) {
		if (*bad)
			syslog(LOG_INFO, "nDPI %s has no dissector, allowed without --inprogress", bad);

		return 0;
	}

	/* a truncated protocol list is a rule iptables-restore would refuse */
	if (snprintf(opt, buf_sz, " -m ndpi --inprogress %s", v) >= (int)buf_sz) {
		*opt = 0;
		return 0;
	}

	return 1;
}
#endif /* TOMATO64 */

/*
 * Remove existing cstats ipt_account rules from the live FORWARD chain.
 *
 * This is used as a narrow fallback after iptables-restore fails while
 * cstats is enabled. It handles stale ipt_account state after LAN
 * address/netmask changes, where an existing --aname, for example "lan",
 * may still be associated with an old --aaddr network.
 *
 * The function intentionally avoids shell pipelines. It dumps the current
 * filter table with iptables-save, parses FORWARD rules in C, and deletes
 * only rules matching "-m account" with LAN account names: lan, lan1, ...
 */
static void ipt_account_cleanup(void)
{
	FILE *fp;
	char tmp[] = "/tmp/ipt_account_cleanup.XXXXXX";
	char path[64], line[1024], copy[1024], lanN[8];
	char *argv[64], *del_argv[64];
	char *save_argv[] = { "iptables-save", "-t", "filter", NULL };
	char *p;
	const char *aname;
	int fd;
	int argc, i, n, br;
	int have_account, have_lan_aname;

	fd = mkstemp(tmp);
	if (fd < 0)
		return;

	close(fd);

	snprintf(path, sizeof(path), ">%s", tmp);

	if (_eval(save_argv, path, 0, NULL) != 0) {
		unlink(tmp);
		return;
	}

	fp = fopen(tmp, "r");
	if (!fp) {
		unlink(tmp);
		return;
	}

	while (fgets(line, sizeof(line), fp)) {
		strlcpy(copy, line, sizeof(copy));

		p = copy;
		argc = 0;

		while (*p) {
			while ((*p == ' ') || (*p == '\t') || (*p == '\r') || (*p == '\n'))
				p++;

			if (!*p)
				break;

			if (argc >= (int)(sizeof(argv) / sizeof(argv[0]) - 1))
				break;

			argv[argc++] = p;

			while (*p && (*p != ' ') && (*p != '\t') && (*p != '\r') && (*p != '\n'))
				p++;

			if (*p)
				*p++ = '\0';
		}

		argv[argc] = NULL;

		if (argc < 6)
			continue;

		if ((strcmp(argv[0], "-A") != 0) || (strcmp(argv[1], "FORWARD") != 0))
			continue;

		have_account = 0;
		have_lan_aname = 0;

		for (i = 2; i < argc; i++) {
			if ((strcmp(argv[i], "-m") == 0) && ((i + 1) < argc) && (strcmp(argv[i + 1], "account") == 0)) {
				have_account = 1;
				i++;
				continue;
			}

			if ((strcmp(argv[i], "--aname") == 0) && ((i + 1) < argc)) {
				aname = argv[i + 1];

				for (br = 0; br < BRIDGE_COUNT; br++) {
					get_bridge_prefix(br, lanN, sizeof(lanN));

					if (strcmp(aname, lanN) == 0) {
						have_lan_aname = 1;
						break;
					}
				}

				i++;
				continue;
			}
		}

		if (!have_account || !have_lan_aname)
			continue;

		if (argc >= (int)(sizeof(del_argv) / sizeof(del_argv[0]) - 1))
			continue;

		del_argv[0] = "iptables";
		del_argv[1] = "-D";
		del_argv[2] = "FORWARD";

		n = 3;
		for (i = 2; i < argc; i++)
			del_argv[n++] = argv[i];

		del_argv[n] = NULL;

		_eval(del_argv, NULL, 0, NULL);
	}

	fclose(fp);
	unlink(tmp);
}

static void ipt_account(void) {
	struct in_addr ipaddr, netmask, network;
	char key[32], lanN[12];
	char netaddrnetmask[] = "255.255.255.255/255.255.255.255 ";
	char *netmask_str;
	char br;

	for (br = 0 ; br < BRIDGE_COUNT; br++) {
		if (*bridge_nvram_get(br, "ifname", key, sizeof(key))) {
			inet_aton(bridge_nvram_get(br, "ipaddr", key, sizeof(key)), &ipaddr);
			netmask_str = bridge_nvram_get(br, "netmask", key, sizeof(key));
			inet_aton(netmask_str, &netmask);

			/* bitwise AND of ip and netmask gives the network */
			network.s_addr = ipaddr.s_addr & netmask.s_addr;

			get_bridge_prefix(br, lanN, sizeof(lanN));
			snprintf(netaddrnetmask, sizeof(netaddrnetmask), "%s/%s", inet_ntoa(network), netmask_str);

			/* ipv4 only */
			ipt_write("-A FORWARD -m account --aaddr %s --aname %s\n", netaddrnetmask, lanN);
		}
	}
}

static void save_webmon(void)
{
	eval("cp", "/proc/webmon_recent_domains", "/var/webmon/domain");
	eval("cp", "/proc/webmon_recent_searches", "/var/webmon/search");
}

static void ipt_webmon(void)
{
	int wmtype, clear, i;
	unsigned int j;
	char t[512];
	char src[128];
	char webdomain[100];
	char websearch[100];
	char *p, *c;
	int ok;

	if (!nvram_get_int("log_wm"))
		return;

	can_enable_fastnat = 0;
	wmtype = nvram_get_int("log_wmtype");
	clear = nvram_get_int("log_wmclear");

#ifndef TOMATO64
#ifdef TCONFIG_BCMARM
	/* disable webmon for ip6tables (ARM) - FIXME */
	ipt_write(":monitor - [0:0]\n");
#else
	ip46t_write(ipv6_enabled, ":monitor - [0:0]\n");
#endif
#else /* TOMATO64 */
	ip46t_write(ipv6_enabled, ":monitor - [0:0]\n");
#endif /* TOMATO64 */
	/* include IPs */
	strlcpy(t, wmtype == 1 ? nvram_safe_get("log_wmip") : "", sizeof(t));
	p = t;
	do {
		if ((c = strchr(p, ',')) != NULL) *c = 0;

		if ((ok = ipt_addr(src, sizeof(src), p, "src", (IPT_V4 | IPT_V6), 0, "webmon", NULL))) {

/* disable webmon for ip6tables (ARM) - FIXME */
#ifndef TOMATO64
#ifndef TCONFIG_BCMARM
#ifdef TCONFIG_IPV6
			if (ipv6_enabled && *wan6face && (ok & IPT_V6))
				ip6t_write("-A FORWARD -o %s %s -j monitor\n", wan6face, src);
#endif
#endif
#else /* TOMATO64 */
#ifdef TCONFIG_IPV6
			if (ipv6_enabled && *wan6face && (ok & IPT_V6))
				ip6t_write("-A FORWARD -o %s %s -j monitor\n", wan6face, src);
#endif
#endif /* TOMATO64 */
			if (ok & IPT_V4) {
				for (j = 1; j <= mwan_count; j++) {
					for (i = 0; i < wanfaces[j - 1].count; ++i) {
						if (*(wanfaces[j - 1].iface[i].name))
							ipt_write("-A FORWARD -o %s %s -j monitor\n", wanfaces[j -1].iface[i].name, src);
					}
				}
			}
		}

		if (!c) break;
		p = c + 1;
	} while (*p);

	/* exclude IPs */
	if (wmtype == 2) {
		strlcpy(t, nvram_safe_get("log_wmip"), sizeof(t));
		p = t;
		do {
			if ((c = strchr(p, ',')) != NULL)
				*c = 0;
			if ((ok = ipt_addr(src, sizeof(src), p, "src", (IPT_V4 | IPT_V6), 0, "webmon", NULL))) {
				if (*src)
#ifndef TOMATO64
#ifdef TCONFIG_BCMARM
					/* disable webmon for ip6tables (ARM) - FIXME */
					ip46t_flagged_write(0, ok, "-A monitor %s -j RETURN\n", src);
#else
					ip46t_flagged_write(ipv6_enabled, ok, "-A monitor %s -j RETURN\n", src);
#endif
#else /* TOMATO64 */
					ip46t_flagged_write(ipv6_enabled, ok, "-A monitor %s -j RETURN\n", src);
#endif /* TOMATO64 */
			}
			if (!c) break;
			p = c + 1;
		} while (*p);
	}

	if (nvram_match("webmon_bkp", "1")) {
		xstart( "/usr/sbin/webmon_bkp", "add" ); /* add jobs to cru */

		snprintf(webdomain, sizeof(webdomain), "--domain_load_file %s/webmon_recent_domains", nvram_safe_get("webmon_dir"));
		snprintf(websearch, sizeof(websearch), "--search_load_file %s/webmon_recent_searches", nvram_safe_get("webmon_dir"));
	}
	else {
		snprintf(webdomain, sizeof(webdomain), "--domain_load_file /var/webmon/domain");
		snprintf(websearch, sizeof(websearch), "--search_load_file /var/webmon/search");
	}

#ifndef TOMATO64
#ifdef TCONFIG_BCMARM
	/* disable webmon for ip6tables - FIXME */
	ipt_write(
#else
	ip46t_write(ipv6_enabled,
#endif
#else /* TOMATO64 */
	ip46t_write(ipv6_enabled,
#endif /* TOMATO64 */
	            "-A monitor -p tcp -m webmon --max_domains %d --max_searches %d %s %s -j RETURN\n",
	            nvram_get_int("log_wmdmax") ? : 1, nvram_get_int("log_wmsmax") ? : 1, (clear & 1) == 0 ? webdomain : "--clear_domain", (clear & 2) == 0 ? websearch : "--clear_search");

	if (nvram_match("webmon_bkp", "1"))
		xstart("/usr/sbin/webmon_bkp", "hourly"); /* make a copy immediately */

#ifndef TOMATO64
#ifdef TCONFIG_BCMARM
	modprobe("ipt_webmon");
#else
	modprobe("xt_webmon");
#endif
#else /* TOMATO64 */
	modprobe("xt_webmon");
#endif /* TOMATO64 */
}

#ifdef TOMATO64
static void raw_table(void)
{
	ipt_write("*raw\n"
	          ":PREROUTING ACCEPT [0:0]\n"
	          ":OUTPUT ACCEPT [0:0]\n");

	if (!nvram_match("nf_ftp", "0"))
		ipt_write("-A PREROUTING -p tcp -m tcp --dport 21 -j CT --helper ftp\n");

	if (!nvram_match("nf_pptp", "0"))
		ipt_write("-A PREROUTING -p tcp -m tcp --dport 1723 -j CT --helper pptp\n");

	/* Always attach the pptp helper to the router's own PPTP (WAN, PPTP client) */
	ipt_write("-A OUTPUT -p tcp -m tcp --dport 1723 -j CT --helper pptp\n");

	if (!nvram_match("nf_sip", "0"))
		ipt_write("-A PREROUTING -p udp -m udp --dport 5060 -j CT --helper sip\n");

	if (!nvram_match("nf_rtsp", "0"))
		ipt_write("-A PREROUTING -p tcp -m tcp --dport 554 -j CT --helper rtsp\n");

	ipt_write("COMMIT\n");
}
#endif /* TOMATO64 */

static void mangle_table(void)
{
	int ttl, i;
	unsigned int j;
#ifdef TCONFIG_BCMARM
	char lan_class[32];
	int n;
#endif	/* TCONFIG_BCMARM */
	char *p;
	char *wanface[MWAN_MAX];

	ip46t_write(ipv6_enabled,
	            "*mangle\n"
	            ":PREROUTING ACCEPT [0:0]\n"
	            ":OUTPUT ACCEPT [0:0]\n");

	if (is_anywanup()) {
		ipt_qos();
		/* 1 for mangle */
		ipt_bwlimit(1);
#ifdef TOMATO64
		/* after qos/bwlimit so an exceeded quota gets the last word */
		ipt_quotas();
#endif /* TOMATO64 */

		p = nvram_safe_get("nf_ttl");
		if (strncmp(p, "c:", 2) == 0) {
			p += 2;
			ttl = atoi(p);
			p = (ttl >= 0 && ttl <= 255) ? "set" : NULL;
		}
		else if ((ttl = atoi(p)) != 0) {
			if (ttl > 0)
				p = "inc";
			else {
				ttl = -ttl;
				p = "dec";
			}
			if (ttl > 255)
				p = NULL;
		}
		else
			p = NULL;

		for (j = 1; j <= mwan_count; j++) {
			wanface[j - 1] = wanfaces[j - 1].iface[0].name;
		}

		if (p) {
			modprobe("xt_HL");

			for (j = 1; j <= mwan_count; j++) {
				if (wanup[j - 1] && *wanface[j - 1]) {
					/* set TTL on primary WANx iface only */
					ipt_write("-I PREROUTING -i %s -j TTL --ttl-%s %d\n"
					          "-I POSTROUTING -o %s -j TTL --ttl-%s %d\n",
					          wanface[j - 1], p, ttl,
					          wanface[j - 1], p, ttl);
				}
			}

#ifdef TCONFIG_IPV6
/* FIXME: IPv6 HL should be configurable separately from TTL.
 *        disable it until GUI setting is implemented.
 */
 #if 0
			if (ipv6_enabled)
				ip6t_write("-I PREROUTING -i %s -j HL --hl-%s %d\n"
				           "-I POSTROUTING -o %s -j HL --hl-%s %d\n",
				           wan6face, p, ttl,
				           wan6face, p, ttl);
 #endif
#endif
		}

		/* Reset Incoming DSCP to 0x00 */
		if (nvram_match("DSCP_fix_enable", "1")) {
			modprobe("xt_DSCP");

			for (j = 1; j <= mwan_count; j++) {
				if (wanup[j - 1] && *wanface[j - 1])
					ipt_write("-I PREROUTING -i %s -j DSCP --set-dscp 0\n", wanface[j - 1]);
			}
		}
	}

	/* Clamp TCP MSS to PMTU of WAN interface (IPv4 & IPv6) */
	if (!nvram_get_int("tcp_clamp_disable")) {
		for (j = 1; j <= mwan_count; j++) {
			for (i = 0; i < wanfaces[j - 1].count; ++i) {
				if (*(wanfaces[j - 1].iface[i].name)) {
					ipt_write("-I FORWARD -o %s -p tcp -m tcp --tcp-flags SYN,RST SYN -j TCPMSS --clamp-mss-to-pmtu\n"
					          "-I FORWARD -i %s -p tcp -m tcp --tcp-flags SYN,RST SYN -j TCPMSS --clamp-mss-to-pmtu\n",
					          wanfaces[j - 1].iface[i].name,
					          wanfaces[j - 1].iface[i].name);
				}
			}
		}
#ifdef TCONFIG_IPV6
		if (ipv6_enabled && *wan6face) {
			ip6t_write("-I FORWARD -o %s -p tcp -m tcp --tcp-flags SYN,RST SYN -j TCPMSS --clamp-mss-to-pmtu\n"
			           "-I FORWARD -i %s -p tcp -m tcp --tcp-flags SYN,RST SYN -j TCPMSS --clamp-mss-to-pmtu\n",
			           wan6face,
			           wan6face);
		}
#endif
	}
	else
		syslog(LOG_INFO, "Firewall: No Clamping of TCP MSS to PMTU of WAN interface"); /* Ex.: case MTU 1500 for ISPs that support RFC 4638 */

#ifdef TCONFIG_BCMARM
	/* set mark for NAT loopback to work if CTF is enabled! (bypass) */
	if (!nvram_get_int("ctf_disable") && !nvram_get_int("nf_loopback")) { /* only for NAT loopback ALL (0 (default)) */
		for (i = 0; i < BRIDGE_COUNT; i++) {
			if ((strcmp(lanface[i], "") != 0) && (strcmp(lanaddr[i], "") != 0)) { /* check LAN setup */
				ip2class(lanaddr[i], lanmask[i], lan_class, sizeof(lan_class));
				ipt_write("-A FORWARD -o %s -s %s -d %s -j MARK --set-mark 0x01/0x7\n", lanface[i], lan_class, lan_class);
			}
		}
		/* keep it simple: mark UDP packets arriving at all ports to bypass CTF */
		ipt_write("-A PREROUTING -p udp -m state --state NEW -j MARK --set-mark 0x01/0x7\n"); /* Append to the end; OpenVPN and Wireguard CTF bypass will be inserted at the head of the chain */
	}

	for (j = 1; j <= mwan_count; j++) {
		for (i = 0; i < wanfaces[j - 1].count; ++i) {
			if ((*(wanfaces[j - 1].iface[i].name)) && (wanup[j - 1])) {
				/* Drop incoming packets which destination IP address is to our LAN side directly */
				for (n = 0; n < BRIDGE_COUNT; n++) {
					if ((strcmp(lanaddr[n], "") != 0 && strcmp(lanmask[n], "") != 0) || (n == 0)) /* note: ipt will correct lanaddr[0] */
						ipt_write("-A PREROUTING -i %s -d %s/%s -j DROP\n", wanfaces[j - 1].iface[i].name, lanaddr[n], lanmask[n]);
				}
			}
		}
	}
#endif /* TCONFIG_BCMARM */

	ipt_routerpolicy();

	ip46t_write(ipv6_enabled, "COMMIT\n");
}

static void nat_table(void)
{
#ifdef TCONFIG_DMZ
	char dst[64];
#endif
#if defined(TCONFIG_DMZ) || defined(TCONFIG_TOR)
	char src[64];
	char t[512];
	char *c;
#endif
	char *p, *b;
	int i, proto;
	unsigned int j;
	char key[24], name[8];
#ifndef TCONFIG_BCMARM
	int n;
#endif /* !TCONFIG_BCMARM */

	ipt_write("*nat\n"
	          ":PREROUTING ACCEPT [0:0]\n"
	          ":POSTROUTING ACCEPT [0:0]\n"
	          ":OUTPUT ACCEPT [0:0]\n"
	          ":%s - [0:0]\n",
	          chain_wan_prerouting);

	/* 2 for nat */
	ipt_bwlimit(2);

	for (j = 1; j <= mwan_count; j++) {
		for (i = 0; i < wanfaces[j - 1].count; ++i) {
			if (*(wanfaces[j - 1].iface[i].name)) {
				/* chain_wan_prerouting */
				if (wanup[j - 1])
					ipt_write("-A PREROUTING -d %s -j %s\n", wanfaces[j - 1].iface[i].ip, chain_wan_prerouting);
#ifndef TCONFIG_BCMARM
				/* Drop incoming packets which destination IP address is to our LAN side directly */
				for (n = 0; n < BRIDGE_COUNT; n++) {
					if ((strcmp(lanaddr[n], "") != 0 && strcmp(lanmask[n], "") != 0) || (n == 0)) /* note: ipt will correct lanaddr[0] */
						ipt_write("-A PREROUTING -i %s -d %s/%s -j DROP\n", wanfaces[j - 1].iface[i].name, lanaddr[n], lanmask[n]);
				}
#endif /* !TCONFIG_BCMARM */
			}
		}
	}

#ifdef TOMATO64
#ifdef TCONFIG_DOCKER
	/* Docker stack bridges are named br-<hex> and would match the "-i br+"
	 * DNS/NTP intercepts below; a DNS container must reach its upstream */
	if (nvram_get_int("docker_enable")) {
		char dpool[24];

		docker_fw_addr(dpool, sizeof(dpool));
		ipt_write("-A PREROUTING -s %s -p udp --dport 53 -j RETURN\n"
		          "-A PREROUTING -s %s -p tcp --dport 53 -j RETURN\n"
		          "-A PREROUTING -s %s -p udp --dport 123 -j RETURN\n",
		          dpool, dpool, dpool);
	}
#endif /* TCONFIG_DOCKER */
#endif /* TOMATO64 */
	if (is_anywanup()) {
		if (nvram_match("dns_intcpt", "1")) {
			/* Need to intercept both TCP and UDP DNS requests for all lan interfaces */
#ifndef TOMATO64
			modprobe("ipt_REDIRECT");
#endif /* TOMATO64 */
			ipt_write("-A PREROUTING -i br+ -p tcp -m tcp --dport 53 -j REDIRECT\n");
			ipt_write("-A PREROUTING -i br+ -p udp -m udp --dport 53 -j REDIRECT\n");
		}

		/* NTP server redir */
		if (nvram_get_int("ntpd_enable") && nvram_get_int("ntpd_server_redir")) {
#ifndef TOMATO64
			modprobe("ipt_REDIRECT");
#endif /* TOMATO64 */
			ipt_write("-A PREROUTING -i br+ -p udp -m udp --dport 123 -j REDIRECT\n");
		}

		/* ICMP packets are always redirected to INPUT chains */
		ipt_write("-A %s -p icmp -j DNAT --to-destination %s\n", chain_wan_prerouting, lanaddr[0]);

#ifdef TCONFIG_DMZ
		/* force remote access to the router if DMZ is enabled */
		if (dmz_remote_access()) {
			strlcpy(t, nvram_safe_get("rmgt_sip"), sizeof(t));
			p = t;
			do {
				if ((c = strchr(p, ',')) != NULL)
					*c = 0;

				ipt_source(p, src, "ra", NULL);

				if (remotemanage)
					ipt_write("-A %s -p tcp -m tcp %s --dport %s -j DNAT --to-destination %s:%d\n", chain_wan_prerouting, src, nvram_safe_get("http_wanport"), lanaddr[0], web_lanport);

				if (nvram_get_int("sshd_remote"))
					ipt_write("-A %s -p tcp -m tcp %s --dport %s -j DNAT --to-destination %s:%s\n", chain_wan_prerouting, src, nvram_safe_get("sshd_rport"), lanaddr[0], nvram_safe_get("sshd_port"));

				if (!c)
					break;

				p = c + 1;
			} while (*p);
		}
#endif /* TCONFIG_DMZ */
		ipt_forward(IPT_TABLE_NAT);
		ipt_triggered(IPT_TABLE_NAT);
	}

#ifdef TCONFIG_UPNP
	if (nvram_get_int("upnp_enable") & 3) {
		ipt_write(":upnp - [0:0]\n"
		          ":pupnp - [0:0]\n");

		for (j = 1; j <= mwan_count; j++) {
			for (i = 0; i < wanfaces[j - 1].count; ++i) {
				if (*(wanfaces[j - 1].iface[i].name)) {
					if (wanup[j - 1])
						/* ! for loopback (all) to work */
						ipt_write("-A PREROUTING -d %s -j upnp\n", wanfaces[j - 1].iface[i].ip);
					else
						ipt_write("-A PREROUTING -i %s -j upnp\n", wanfaces[j - 1].iface[i].name);
				}
			}
		}
	}
#endif /* TCONFIG_UPNP */

#ifdef TOMATO64
#ifdef TCONFIG_DOCKER
	/* published container ports; filled by docker_fw_apply() (rc/docker_fw.c).
	 * After the port forward and upnp jumps, so those win on a clash. */
	if (nvram_get_int("docker_enable"))
		ipt_write(":DOCKER-DNAT - [0:0]\n"
		          ":DOCKER-OUT - [0:0]\n"
		          "-A PREROUTING -j DOCKER-DNAT\n"
		          "-A OUTPUT -j DOCKER-OUT\n");
#endif /* TCONFIG_DOCKER */
#endif /* TOMATO64 */

#if defined(TOMATO64) && defined(TCONFIG_FULLCONENAT)
	/* Full cone NAT inbound restore. This mirrors the POSTROUTING FULLCONENAT
	 * rule (see foreach_wan_nat): the PREROUTING target restores the NAT
	 * mapping for unsolicited inbound packets, which is what makes the mapping
	 * endpoint-independent. Without it the NAT degrades to symmetric.
	 * Emitted after the WANPREROUTING and upnp jumps so explicit port forwards
	 * and UPnP/NAT-PMP forwards take precedence on any port collision;
	 * FULLCONENAT only restores stored mappings for ports not already forwarded. */
	if (nvram_get_int("ne_snat") == 2) {
		for (j = 1; j <= MWAN_MAX; j++) {
			for (i = 0; i < wanfaces[j - 1].count; ++i) {
				if (*(wanfaces[j - 1].iface[i].name) && wanup[j - 1])
					ipt_write("-A PREROUTING -i %s -j FULLCONENAT\n", wanfaces[j - 1].iface[i].name);
			}
		}
	}
#endif /* TOMATO64 && TCONFIG_FULLCONENAT */

#ifdef TCONFIG_TOR
	/* TOR */
	if (tor_runtime_enabled() && !nvram_get_int("tor_solve_only")) {
		char *torports;
		char *toriface = nvram_safe_get("tor_iface");
		char *tortrans = nvram_safe_get("tor_transport");
		char buf[8];
		int done = 0;

		if (nvram_match("tor_ports", "custom"))
			torports = nvram_safe_get("tor_ports_custom");
		else
			torports = nvram_safe_get("tor_ports");

		for (i = 0; i < BRIDGE_COUNT; i++) {
			snprintf(buf, sizeof(buf), "br%d", i);

			if (done == 0 && nvram_match("tor_iface", buf) && ((strcmp(lanaddr[i], "") != 0) || (i == 0))) {
				ipt_write("-A PREROUTING -i %s -p tcp -m multiport --dport %s ! -d %s -j DNAT --to-destination %s:%s\n",
				           toriface, torports, lanaddr[i], lanaddr[i], tortrans);
				done = 1;
			}
		}
		if (done == 0) {
			strlcpy(t, nvram_safe_get("tor_users"), sizeof(t));
			p = t;
			do {
				if ((c = strchr(p, ',')) != NULL)
					*c = 0;

				if (ipt_source_strict(p, src, "tor", NULL))
					ipt_write("-A PREROUTING %s -p tcp -m multiport --dport %s ! -d %s -j DNAT --to-destination %s:%s\n",
					           src, torports, lanaddr[0], lanaddr[0], tortrans);

				if (!c)
					break;

				p = c + 1;
			} while (*p);
		}
	}
#endif

#ifdef TCONFIG_SNMP
	if (nvram_match("snmp_enable", "1") && nvram_match("snmp_remote", "1"))
		ipt_write("-A %s -p udp --dport %s -j DNAT --to-destination %s\n", chain_wan_prerouting, nvram_safe_get("snmp_port"), lanaddr[0]);
#endif

	if (is_anywanup()) {
#ifdef TCONFIG_DMZ
		if (dmz_dst(dst, sizeof(dst))) {
			strlcpy(t, nvram_safe_get("dmz_sip"), sizeof(t));
			p = t;
			do {
				if ((c = strchr(p, ',')) != NULL)
					*c = 0;

				if (ipt_source_strict(p, src, "dmz", NULL))
					ipt_write("-A %s %s -j DNAT --to-destination %s\n", chain_wan_prerouting, src, dst);

				if (!c)
					break;

				p = c + 1;
			} while (*p);
		}
#endif /* TCONFIG_DMZ */
	}

	p = "";
#ifdef TCONFIG_IPV6
	switch (get_ipv6_service()) {
	case IPV6_6IN4:
		/* avoid NATing proto-41 packets when using 6in4 tunnel */
		p = "! -p 41";
		break;
	}
#endif

#if defined(TOMATO64) && defined(TCONFIG_FULLCONENAT)
	if (nvram_get_int("ne_snat") == 2)
		modprobe("xt_FULLCONENAT");
#endif /* TOMATO64 && TCONFIG_FULLCONENAT */

	for (j = 1; j <= mwan_count; j++) {
		foreach_wan_nat(wanup[j - 1], wanfaces[j - 1], p);
	}

#ifdef TCONFIG_PPTPD
	/* PPTP Client NAT */
	pptpc_firewall("POSTROUTING", p, ipt_write);
#endif

	for (j = 1; j <= mwan_count; j++) {
		get_wan_prefix(j, name, sizeof(name));
		proto = get_wanx_proto(name);
		if ((proto != WP_PPPOE) && (proto != WP_DHCP) && (proto != WP_STATIC))
			continue;

		b = prefix_nvram_get(name, "modem_ipaddr", key, sizeof(key));
		if ((!b) || (!*b) || (nvram_match(key, "0.0.0.0")) || (foreach_wif(1, NULL, is_sta)))
			continue;

		ipt_write("-A POSTROUTING -o %s -d %s -j MASQUERADE\n",
		          prefix_nvram_get(name, "ifname", key, sizeof(key)), b);
	}

	switch (nvram_get_int("nf_loopback")) {
		case 1: /* 1 = forwarded-only */
		case 2: /* 2 = disable */
		break;
		default: /* 0 = all (same as block_loopback=0) */
			for (i = 0; i < BRIDGE_COUNT; i++) {
				if ((strcmp(lanface[i], "") != 0 && strcmp(lanmask[i], "") != 0) || (i == 0))
					ipt_write("-A POSTROUTING -o %s -s %s/%s -d %s/%s -j SNAT --to-source %s\n", lanface[i], lanaddr[i], lanmask[i], lanaddr[i], lanmask[i], lanaddr[i]);
			}
		break;
	}

#ifdef TOMATO64
#ifdef TCONFIG_DOCKER
	/* containers reach a LAN from the router's address there, as with stock
	 * Docker: LAN devices need no route back to the container networks, and
	 * their own 172.x networks (Docker, VPNs) cannot swallow the replies.
	 * Which LANs a container may reach at all is up to DOCKER-FWD. */
	if (nvram_get_int("docker_enable")) {
		char dpool[24], dbip[24];

		docker_fw_addr(dpool, sizeof(dpool));
		docker_fw_bip(dbip, sizeof(dbip));
		for (i = 0; i < BRIDGE_COUNT; i++) {
			if (strcmp(lanface[i], "") == 0)
				continue;
			ipt_write("-A POSTROUTING -s %s -o %s -j MASQUERADE\n"
			          "-A POSTROUTING -s %s -o %s -j MASQUERADE\n",
			          dpool, lanface[i], dbip, lanface[i]);
		}

		/* a container to a published port through the router's address
		 * (DOCKER-DNAT, rc/docker_fw.c): from the router, or the reply would
		 * go straight back to the container, which expects the router */
		ipt_write("-A POSTROUTING -s %s -d %s -m conntrack --ctstate DNAT -j MASQUERADE\n"
		          "-A POSTROUTING -s %s -d %s -m conntrack --ctstate DNAT -j MASQUERADE\n"
		          "-A POSTROUTING -s %s -d %s -m conntrack --ctstate DNAT -j MASQUERADE\n"
		          "-A POSTROUTING -s %s -d %s -m conntrack --ctstate DNAT -j MASQUERADE\n",
		          dpool, dpool, dpool, dbip, dbip, dpool, dbip, dbip);

		/* the router to 127.0.0.1:<published port> (DOCKER-OUT): a container
		 * cannot answer 127.0.0.1 (route_localnet set by rc/docker_fw.c) */
		ipt_write("-A POSTROUTING -s 127.0.0.0/8 -o br-+ -j MASQUERADE\n"
		          "-A POSTROUTING -s 127.0.0.0/8 -o docker0 -j MASQUERADE\n");
	}
#endif /* TCONFIG_DOCKER */
#endif /* TOMATO64 */

	ipt_write("COMMIT\n");
}

static void filter_input(void)
{
	char s[64];
	char t[512];
	char buf[8];
	char *en;
	char *sec;
	char *hit;
	int i, n;
	unsigned int mwan;
	char *p, *c;
	char lanN_ifname[] = "lanXX_ifname";
	char lanN_ifname2[] = "lanXX_ifname";
	char lanN_ipaddr[] = "lanXX_ipaddr";
	char br, br2;

#ifdef TCONFIG_BCMARM
	/* 3 for filter */
	ipt_bwlimit(3);
#endif

	for (mwan = 1; mwan <= mwan_count; mwan++) {
		foreach_wan_input(wanup[mwan - 1], wanfaces[mwan - 1]);
	}

	ipt_write("-A INPUT -m state --state INVALID -j DROP\n"
	          "-A INPUT -m state --state RELATED,ESTABLISHED -j ACCEPT\n");
#ifdef TOMATO64
#ifdef TCONFIG_DOCKER
	/* containers to the router (DNS, NTP), host-network container ports from the WAN */
	if (nvram_get_int("docker_enable"))
		ipt_write(":DOCKER-IN - [0:0]\n"
		          "-A INPUT -j DOCKER-IN\n");
#endif /* TCONFIG_DOCKER */
#endif /* TOMATO64 */

	strlcpy(s, nvram_safe_get("ne_shlimit"), sizeof(s));

	if ((vstrsep(s, ",", &en, &hit, &sec) == 3) && ((n = atoi(en) & 3) != 0)) {
		modprobe("xt_recent");

		ipt_write("-N shlimit\n"
		          "-A shlimit -m recent --set --name shlimit\n"
		          "-A shlimit -m recent --update --hitcount %d --seconds %s --name shlimit -j %s\n",
		          atoi(hit) + 1, sec, chain_in_drop);

		if (n & 1) {
			ipt_write("-A INPUT -p tcp --dport %s -m state --state NEW -j shlimit\n", nvram_safe_get("sshd_port"));
			if (nvram_get_int("sshd_remote") && nvram_invmatch("sshd_rport", nvram_safe_get("sshd_port"))) {
				ipt_write("-A INPUT -p tcp --dport %s -m state --state NEW -j shlimit\n", nvram_safe_get("sshd_rport"));
			}
		}
		if (n & 2)
			ipt_write("-A INPUT -p tcp --dport %s -m state --state NEW -j shlimit\n", nvram_safe_get("telnetd_port"));
	}

	/* Protect against brute force on port defined for remote GUI access */
	if (remotemanage && nvram_get_int("http_wanport_bfm")) {
		modprobe("xt_recent");

		ipt_write("-N wwwlimit\n"
		          "-A wwwlimit -m recent --set --name www\n"
		          "-A wwwlimit -m recent --update --hitcount 20 --seconds 3 --name www -j %s\n",
		          chain_in_drop);

#ifdef TCONFIG_DMZ
		if (dmz_remote_access())
			ipt_write("-A INPUT -p tcp --dport %d -m state --state NEW -j wwwlimit\n", web_lanport);
		else
#endif
			ipt_write("-A INPUT -p tcp --dport %s -m state --state NEW -j wwwlimit\n", nvram_safe_get("http_wanport"));
	}

#ifdef TCONFIG_FTP
	strlcpy(s, nvram_safe_get("ftp_limit"), sizeof(s));
	if ((vstrsep(s, ",", &en, &hit, &sec) == 3) && (atoi(en)) && (nvram_get_int("ftp_enable") == 1)) {
		modprobe("xt_recent");

		ipt_write("-N ftplimit\n"
		          "-A ftplimit -m recent --set --name ftp\n"
		          "-A ftplimit -m recent --update --hitcount %d --seconds %s --name ftp -j %s\n",
		          atoi(hit) + 1, sec, chain_in_drop);
	}
#endif

	ipt_write("-A INPUT -i lo -j ACCEPT\n");

	if (nvram_get_int("fw_strict_input")) {
		for (br = 0; br < BRIDGE_COUNT; br++) {
			get_bridge_nvram_key(br, "ifname", lanN_ifname, sizeof(lanN_ifname));
			if (strncmp(nvram_safe_get(lanN_ifname), "br", 2) == 0) {
				for (br2 = 0; br2 < BRIDGE_COUNT; br2++) {
					if (br == br2)
						continue;

					get_bridge_nvram_key(br2, "ifname", lanN_ifname2, sizeof(lanN_ifname2));
					if (strncmp(nvram_safe_get(lanN_ifname2), "br", 2) == 0) {

						get_bridge_nvram_key(br2, "ipaddr", lanN_ipaddr, sizeof(lanN_ipaddr));

						ipt_write("-A INPUT -i %s -d %s -j DROP\n", nvram_safe_get(lanN_ifname), nvram_safe_get(lanN_ipaddr));
					}
				}
			}
		}
	}

	ipt_write("-A INPUT -i %s -j ACCEPT\n", lanface[0]);

	for (i = 1 ; i < BRIDGE_COUNT; i++) {
		if (strcmp(lanface[i], "") != 0)
			ipt_write("-A INPUT -i %s -j ACCEPT\n", lanface[i]);
	}
#ifdef TOMATO64
	wifi_bridge_input(ipt_write);
#endif /* TOMATO64 */

#ifdef TCONFIG_IPV6
	n = get_ipv6_service();
	switch (n) {
	case IPV6_ANYCAST_6TO4:
	case IPV6_6IN4:
		/* Accept ICMP requests from the remote tunnel endpoint */
		if (n == IPV6_ANYCAST_6TO4)
			snprintf(s, sizeof(s), "192.88.99.%d", nvram_get_int("ipv6_relay"));
		else
			strlcpy(s, nvram_safe_get("ipv6_tun_v4end"), sizeof(s));

		if (*s && strcmp(s, "0.0.0.0") != 0)
			ipt_write("-A INPUT -p icmp -s %s -j %s\n", s, chain_in_accept);

		ipt_write("-A INPUT -p 41 -j %s\n", chain_in_accept);
		break;
	}
#endif

	/* ICMP request from WAN interface */
	if (nvram_match("block_wan", "0")) {
		if (nvram_match("block_wan_limit", "0")) {
			/* allow ICMP echo/traceroute packets to be received */
			ipt_write("-A INPUT -p icmp --icmp-type 8 -m state --state NEW,ESTABLISHED,RELATED -j %s\n", chain_in_accept);
			ipt_write("-A INPUT -p icmp --icmp-type 30 -m state --state NEW,ESTABLISHED,RELATED -j %s\n", chain_in_accept);
			/* allow udp traceroute packets */
			ipt_write("-A INPUT -p udp --dport 33434:33534 -j %s\n", chain_in_accept);
		}
		else {
			/* allow ICMP echo/traceroute packets to be received, but restrict the flow to avoid ping flood attacks */
			ipt_write("-A INPUT -p icmp --icmp-type 8 -m state --state NEW,ESTABLISHED,RELATED -m limit --limit %d/second -j %s\n", nvram_get_int("block_wan_limit_icmp"), chain_in_accept);
			ipt_write("-A INPUT -p icmp --icmp-type 30 -m state --state NEW,ESTABLISHED,RELATED -m limit --limit %d/second -j %s\n", nvram_get_int("block_wan_limit_icmp"), chain_in_accept);
			/* allow udp traceroute packets, but restrict the flow to avoid ping flood attacks */
			ipt_write("-A INPUT -p udp --dport 33434:33534 -m limit --limit %d/second -j %s\n", nvram_get_int("block_wan_limit_icmp"), chain_in_accept);
		}
	}

	/* Accept incoming packets from broken dhcp servers, which are sending replies
	 * from addresses other than used for query. This could lead to a lower level
	 * of security, so allow to disable it via nvram variable.
	 */
	if (nvram_invmatch("wan_dhcp_pass", "0")) {
		for (mwan = 1; mwan <= mwan_count; mwan++) {
			get_wan_prefix(mwan, buf, sizeof(buf));
			if (using_dhcpc(buf)) {
				ipt_write("-A INPUT -p udp --sport 67 --dport 68 -j %s\n", chain_in_accept);
				break;
			}
		}
	}

	strlcpy(t, nvram_safe_get("rmgt_sip"), sizeof(t));
	p = t;
	do {
		if ((c = strchr(p, ',')) != NULL)
			*c = 0;

		if (ipt_source(p, s, "remote management", NULL)) {
			if (remotemanage) {
#ifdef TCONFIG_DMZ
				if (dmz_remote_access())
					ipt_write("-A INPUT -p tcp %s --dport %d -j %s\n", s, web_lanport, chain_in_accept);
				else
#endif
					ipt_write("-A INPUT -p tcp %s --dport %s -j %s\n", s, nvram_safe_get("http_wanport"), chain_in_accept);
			}

			if (nvram_get_int("sshd_remote")) {
#ifdef TCONFIG_DMZ
				if (dmz_remote_access())
					ipt_write("-A INPUT -p tcp %s --dport %s -j %s\n", s, nvram_safe_get("sshd_port"), chain_in_accept);
				else
#endif
					ipt_write("-A INPUT -p tcp %s --dport %s -j %s\n", s, nvram_safe_get("sshd_rport"), chain_in_accept);
			}
		}

		if (!c)
			break;

		p = c + 1;
	} while (*p);

#ifdef TCONFIG_SNMP
	if (nvram_match("snmp_enable", "1") && nvram_match("snmp_remote", "1")) {
		strlcpy(t, nvram_safe_get("snmp_remote_sip"), sizeof(t));
		p = t;
		do {
			if ((c = strchr(p, ',')) != NULL)
				*c = 0;

			if (ipt_source(p, s, "snmp", "remote"))
				ipt_write("-A INPUT -p udp %s --dport %s -j %s\n", s, nvram_safe_get("snmp_port"), chain_in_accept);

			if (!c)
				break;

			p = c + 1;
		} while (*p);
	}
#endif

	/* IGMP query from WAN interface */
	if ((nvram_match("multicast_pass", "1")) || (nvram_match("udpxy_enable", "1")))
		ipt_write("-A INPUT -p igmp -d 224.0.0.0/4 -j ACCEPT\n"
		          "-A INPUT -p udp -d 224.0.0.0/4 ! --dport 1900 -j ACCEPT\n");

	/* Routing protocol, RIP, accept */
	if (nvram_invmatch("dr_wan_rx", "0"))
		ipt_write("-A INPUT -p udp --dport 520 -j ACCEPT\n");

#ifdef TCONFIG_PPTPD
	/* Add for pptp client */
	pptpc_firewall("INPUT", "", ipt_write);
#endif

	/* NTP server LAN & WAN */
	if (nvram_get_int("ntpd_enable") == 2)
		ipt_write("-A INPUT -p udp -m udp --dport 123 -j %s\n", chain_in_accept);

	/* default policy: DROP */
}

static void filter_forward(void)
{
	char dst[128];
	char src[128];
#ifdef TCONFIG_DMZ
	char buffer[512];
#endif
	char lanAccess[(BRIDGE_COUNT * BRIDGE_COUNT) + 1];
	const char *d, *sbr, *saddr, *dbr, *daddr, *desc;
#ifdef TCONFIG_DMZ
	char *p, *c;
#endif
	char br, br2;
	char *nv, *nvp, *b;
	char lanN_ifname[] = "lanXX_ifname";
	char lanN_ifname2[] = "lanXX_ifname";
	unsigned int i, j;

#ifdef TOMATO64
	{
		const char *fc_udp = "";
#ifdef TCONFIG_FULLCONENAT
		/* Full cone NAT (ne_snat == 2) and flow offload are mutually exclusive
		 * for UDP: an offloaded UDP flow bypasses the netfilter slow path,
		 * which breaks full-cone mapping maintenance (inbound packets from a
		 * new source no longer reach xt_FULLCONENAT). Keep UDP off the offload
		 * fast path so the full-cone target sees every UDP packet. */
		if (nvram_get_int("ne_snat") == 2)
			fc_udp = "! -p udp ";
#endif /* TCONFIG_FULLCONENAT */
		if (nvram_match("flow_offloading", "1")) {
			ip46t_write(ipv6_enabled, "-A FORWARD -m state --state RELATED,ESTABLISHED %s-j FLOWOFFLOAD\n", fc_udp);
		} else if (nvram_match("flow_offloading", "2")) {
#ifdef TOMATO64_BCM53XX
			modprobe("ctf");
#endif /* TOMATO64_BCM53XX */
			ip46t_write(ipv6_enabled, "-A FORWARD -m state --state RELATED,ESTABLISHED %s-j FLOWOFFLOAD --hw\n", fc_udp);
		}
#ifdef TOMATO64_BCM53XX
		f_write_string("/sys/module/ctf/parameters/bridge", (nvram_match("flow_offloading", "2") && !foreach_wif(1, NULL, is_wet)) ? "1" : "0", 0, 0);
#endif /* TOMATO64_BCM53XX */
	}
#endif /* TOMATO64 */

#ifdef TCONFIG_IPV6
	if (ipv6_enabled)
		ip6t_write("-A FORWARD -m rt --rt-type 0 -j DROP\n");
#endif

#ifdef TOMATO64
#ifdef TCONFIG_DOCKER
	/* traffic from containers: DOCKER-FWD (rc/docker_fw.c) accepts what each
	 * container may reach; the rest falls through to the default DROP. Ahead
	 * of the "-i br+" DoT/DoQ block, which would also catch br-<hex> bridges. */
	if (nvram_get_int("docker_enable")) {
		char dpool[24], dbip[24];

		docker_fw_addr(dpool, sizeof(dpool));
		docker_fw_bip(dbip, sizeof(dbip));
		ipt_write(":DOCKER-FWD - [0:0]\n"
		          "-A FORWARD -s %s -j DOCKER-FWD\n"
		          "-A FORWARD -s %s -j DOCKER-FWD\n",
		          dpool, dbip);
	}
#endif /* TCONFIG_DOCKER */
#endif /* TOMATO64 */
	/* Prevent LAN clients from bypassing local DNS via DoT or DoQ */
	if (nvram_get_int("dns_block_dotq")) {
		ip46t_write(ipv6_enabled, "-A FORWARD -i br+ -p tcp --dport 853 -j REJECT\n");
		ip46t_write(ipv6_enabled, "-A FORWARD -i br+ -p udp --dport 853 -j REJECT\n");
	}

	if (nvram_match("cstats_enable", "1"))
		ipt_account();

	for (i = 0; i < BRIDGE_COUNT; i++) {
		if ((strcmp(lanface[i], "") != 0) || (i == 0))
			ip46t_write(ipv6_enabled, "-A FORWARD -i %s -o %s -j ACCEPT\n", lanface[i], lanface[i]); /* accept all lan to lan */
	}

	memset(lanAccess, '0', sizeof(lanAccess));
	lanAccess[BRIDGE_COUNT * BRIDGE_COUNT] = '\0';

	nvp = nv = strdup(nvram_safe_get("lan_access"));
	if (nv) {
		while ((b = strsep(&nvp, ">")) != NULL) {
			/*
			 * 1<0<1.2.3.4<1<5.6.7.8<30,45-50<desc
			 *
			 * 1 = enabled
			 * 0 = src bridge
			 * 1.2.3.4 = src addr
			 * 1 = dst bridge
			 * 5.6.7.8 = dst addr
			 * desc = desc
			 */
			int src_f, dst_f;

			if ((vstrsep(b, "<", &d, &sbr, &saddr, &dbr, &daddr, &desc) < 6) || (*d != '1'))
				continue;
			if (!(src_f = ipt_addr(src, sizeof(src), saddr, "src", (IPT_V4 | IPT_V6), 0, "LAN access", desc)))
				continue;
			if (!(dst_f = ipt_addr(dst, sizeof(dst), daddr, "dst", (IPT_V4 | IPT_V6), 0, "LAN access", desc)))
				continue;

			ip46t_flagged_write(ipv6_enabled, src_f & dst_f, "-A FORWARD -i %s%s -o %s%s %s %s -j ACCEPT\n", "br", sbr, "br", dbr, src, dst);

			if ((strcmp(src, "") == 0) && (strcmp(dst, "") == 0) &&
			    (*sbr >= '0') && (*sbr < '0' + BRIDGE_COUNT) &&
			    (*dbr >= '0') && (*dbr < '0' + BRIDGE_COUNT)) {
				lanAccess[((*sbr - '0') + (*dbr - '0') * BRIDGE_COUNT)] = '1';
			}
		}
	}
	free(nv);

	ip46t_write(ipv6_enabled, "-A FORWARD -m state --state INVALID -j DROP\n"); /* drop if INVALID state */

	if (is_anywanup()) {
		ipt_restrictions();

#ifndef TOMATO64
#ifdef TCONFIG_L7
		ipt_layer7_inbound();
#endif
#endif /* TOMATO64 */
#ifdef TOMATO64
		ipt_ndpi_inbound();
#endif /* TOMATO64 */
	}

	ipt_webmon();

	ip46t_write(ipv6_enabled,
	            ":wanin - [0:0]\n"
	            ":wanout - [0:0]\n"
	            "-A FORWARD -m state --state RELATED,ESTABLISHED -j ACCEPT\n"); /* already established or related (via helper) */
#ifdef TOMATO64
#ifdef TCONFIG_DOCKER
	/* traffic to containers (published ports, DNATed): after INVALID and the restrictions */
	if (nvram_get_int("docker_enable")) {
		char dpool[24], dbip[24];

		docker_fw_addr(dpool, sizeof(dpool));
		docker_fw_bip(dbip, sizeof(dbip));
		ipt_write("-A FORWARD -d %s -j DOCKER-FWD\n"
		          "-A FORWARD -d %s -j DOCKER-FWD\n",
		          dpool, dbip);
	}
#endif /* TCONFIG_DOCKER */
#endif /* TOMATO64 */

#if defined(TOMATO64) && defined(TCONFIG_FULLCONENAT)
	/* Full cone NAT: accept unsolicited inbound UDP that the PREROUTING
	 * FULLCONENAT target restored (DNAT'd) to a LAN client. Such packets come
	 * from a new external source, so they are a NEW conntrack flow and would
	 * otherwise be dropped by the default-DROP FORWARD policy (Tomato only
	 * accepts RELATED,ESTABLISHED and explicit port forwards). Accepting the
	 * DNAT conntrack state here is what makes the mapping a true full cone -
	 * any external host may reach the mapped port. UDP only, matching the
	 * module (other protos behave as MASQUERADE). */
	if (nvram_get_int("ne_snat") == 2) {
		for (j = 1; j <= MWAN_MAX; j++) {
			for (i = 0; i < (unsigned int)wanfaces[j - 1].count; ++i) {
				if (*(wanfaces[j - 1].iface[i].name))
					ipt_write("-A FORWARD -i %s -p udp -m conntrack --ctstate DNAT -j ACCEPT\n", wanfaces[j - 1].iface[i].name);
			}
		}
	}
#endif /* TOMATO64 && TCONFIG_FULLCONENAT */

	/* IPv4 IPSec */
	if (nvram_match("ipsec_pass", "1") || nvram_match("ipsec_pass", "3")) {
		for (j = 1; j <= mwan_count; j++) {
			for (i = 0; i < (unsigned int)wanfaces[j - 1].count; ++i) {
				if (*(wanfaces[j - 1].iface[i].name))
					ipt_write("-A FORWARD -i %s -p esp -j ACCEPT\n"				/* ESP */
					          "-A FORWARD -i %s -p ah -j ACCEPT\n"				/* AH */
					          "-A FORWARD -i %s -p udp --dport 500 -j ACCEPT\n"		/* IKE */
					          "-A FORWARD -i %s -p udp --dport 4500 -j ACCEPT\n",		/* NAT-T */
					          wanfaces[j -1].iface[i].name, wanfaces[j - 1].iface[i].name, wanfaces[j - 1].iface[i].name, wanfaces[j - 1].iface[i].name);
			}
		}
	}

	for (br = 0; br < BRIDGE_COUNT; br++) {
		get_bridge_nvram_key(br, "ifname", lanN_ifname, sizeof(lanN_ifname));
		if (strncmp(nvram_safe_get(lanN_ifname), "br", 2) == 0) {
			for (br2 = 0; br2 < BRIDGE_COUNT; br2++) {
				if (br == br2)
					continue;

				if (lanAccess[((br)+(br2) * BRIDGE_COUNT)] == '1')
					continue;

				get_bridge_nvram_key(br2, "ifname", lanN_ifname2, sizeof(lanN_ifname2));

				if (strncmp(nvram_safe_get(lanN_ifname2), "br", 2) == 0)
					ip46t_write(ipv6_enabled, "-A FORWARD -i %s -o %s -j DROP\n", nvram_safe_get(lanN_ifname), nvram_safe_get(lanN_ifname2));
			}
//			ip46t_write(ipv6_enabled, "-A FORWARD -i %s -j %s\n", nvram_safe_get(lanN_ifname), chain_out_accept);
		}
	}

#ifdef TCONFIG_IPV6
	if (ipv6_enabled) {
		/* Filter out invalid WAN->WAN connections */
		if (*wan6face)
//			ip6t_write("-A FORWARD -o %s ! -i %s -j %s\n", wan6face, lanface[0], chain_in_drop); /* we can't drop connections from WAN to LAN1-3 */
			ip6t_write("-A FORWARD -o %s -i %s -j %s\n", wan6face, wan6face, chain_in_drop); /* drop connection from WAN -> WAN only */

		modprobe("xt_length");
		ip6t_write("-A FORWARD -p ipv6-nonxt -m length --length 40 -j ACCEPT\n");

		/* ICMPv6 rules */
		for (i = 0; i < sizeof(allowed_icmpv6)/sizeof(int); ++i) {
			if ((allowed_icmpv6[i] == 128) && !nvram_get_int("block_wan")) /* ratelimit ipv6 ping */
				ip6t_write("-A FORWARD -p ipv6-icmp --icmpv6-type %i -m limit --limit 5/s -j %s\n", allowed_icmpv6[i], chain_in_accept);
			else
				ip6t_write("-A FORWARD -p ipv6-icmp --icmpv6-type %i -j %s\n", allowed_icmpv6[i], chain_in_accept);
		}

		/* IPv6 IPSec - RFC 6092 */
		if (*wan6face && (nvram_match("ipsec_pass", "1") || nvram_match("ipsec_pass", "2")))
			ip6t_write("-A FORWARD -i %s -p esp -j ACCEPT\n"		/* ESP */
			           "-A FORWARD -i %s -p udp --dport 500 -j ACCEPT\n",	/* IKE */
			           wan6face, wan6face);

		/* IPv6 */
		if (*wan6face)
			ip6t_write("-A FORWARD -i %s -j wanin\n"			/* generic from wan */
			           "-A FORWARD -o %s -j wanout\n",			/* generic to wan */
			           wan6face, wan6face);
	}
#endif /* TCONFIG_IPV6 */

	/* IPv4 */
	for (j = 1; j <= mwan_count; j++) {
		for (i = 0; i < (unsigned int)wanfaces[j - 1].count; ++i) {
			if (*(wanfaces[j - 1].iface[i].name))
				ipt_write("-A FORWARD -i %s -j wanin\n"			/* generic from wan */
				          "-A FORWARD -o %s -j wanout\n",		/* generic to wan */
				          wanfaces[j - 1].iface[i].name, wanfaces[j - 1].iface[i].name);
		}
	}

#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
#ifdef TCONFIG_IPV6
	kill_switch(ipt_write, ip6t_write);
#else
	kill_switch(ipt_write);
#endif
#endif

#ifdef TCONFIG_PPTPD
	/* Add for pptp client */
	pptpc_firewall("FORWARD", "", ipt_write);
#endif

	for (br = 0; br < BRIDGE_COUNT; br++) {
		get_bridge_nvram_key(br, "ifname", lanN_ifname, sizeof(lanN_ifname));
		if (strncmp(nvram_safe_get(lanN_ifname), "br", 2) == 0)
			ip46t_write(ipv6_enabled, "-A FORWARD -i %s -j %s\n", nvram_safe_get(lanN_ifname), chain_out_accept);
	}
#ifdef TOMATO64
	wifi_bridge_forward(ipt_write);
#endif /* TOMATO64 */

#ifdef TCONFIG_IPV6
	/* IPv6 forward LAN->WAN accept */
	if (ipv6_enabled) {
		for (i = 0; i < BRIDGE_COUNT; i++) {
			if (*wan6face && ((strcmp(lanface[i], "") != 0) || (i == 0)))
				ip6t_write("-A FORWARD -i %s -o %s -j %s\n", lanface[i], wan6face, chain_out_accept);
		}
	}
#endif

#ifdef TCONFIG_UPNP
	/* miniupnp - prepare filter table */
	if (nvram_get_int("upnp_enable") & 3) {
		/* IPv4 - upnp chain for filter */
		ipt_write(":upnp - [0:0]\n");
		for (j = 1; j <= mwan_count; j++) {
			for (i = 0; i < (unsigned int)wanfaces[j - 1].count; ++i) {
				if (*(wanfaces[j - 1].iface[i].name))
					ipt_write("-A FORWARD -i %s -j upnp\n", wanfaces[j - 1].iface[i].name);
			}
		}
#ifdef TCONFIG_IPV6
		/* IPv6 - MINIUPNPD chain for filter6 */
		if (ipv6_enabled) {
			ip6t_write(":MINIUPNPD - [0:0]\n"
				   "-A FORWARD -i %s ! -o %s -j MINIUPNPD\n", wan6face, wan6face);
		}
#endif
	}
#endif /* TCONFIG_UPNP */

	if (is_anywanup()) {
		if ((nvram_match("multicast_pass", "1")) || (nvram_match("udpxy_enable", "1")))
			ipt_write("-A wanin -p udp -d 224.0.0.0/4 -j %s\n", chain_in_accept);

		ipt_triggered(IPT_TABLE_FILTER);
		ipt_forward(IPT_TABLE_FILTER);
#ifdef TCONFIG_IPV6
		if (ipv6_enabled)
			ip6t_forward();
#endif
#ifdef TCONFIG_DMZ
		if (dmz_dst(dst, sizeof(dst))) {
			dmz_ifname[0] = '\0';
			if (!lan_ifname_for_ipv4(dst, dmz_ifname, sizeof(dmz_ifname)))
				strlcpy(dmz_ifname, lanface[0], sizeof(dmz_ifname)); /* preserve legacy fallback */

			strlcpy(buffer, nvram_safe_get("dmz_sip"), sizeof(buffer));
			p = buffer;
			do {
				if ((c = strchr(p, ',')) != NULL)
					*c = 0;

				if (ipt_source(p, src, "dmz", NULL))
					ipt_write("-A FORWARD -o %s %s -d %s -j %s\n", dmz_ifname, src, dst, chain_in_accept);

				if (!c)
					break;

				p = c + 1;
			} while (*p);
		}
#endif /* TCONFIG_DMZ */
	}
	/* default policy: DROP */
}

static void filter_log(void)
{
	int n;
	char limit[128];

	n = nvram_get_int("log_limit");
	if ((n >= 1) && (n <= 9999))
		snprintf(limit, sizeof(limit), "-m limit --limit %d/m", n);
	else
		limit[0] = 0;

#ifdef TCONFIG_IPV6
#ifndef TOMATO64
	if (ipv6_enabled)
		modprobe("ip6t_LOG");
#endif /* TOMATO64 */
#endif
	if ((*chain_in_drop == 'l') || (*chain_out_drop == 'l'))
		ip46t_write(ipv6_enabled,
		            ":logdrop - [0:0]\n"
		            "-A logdrop -m state --state NEW %s -j LOG --log-prefix \"DROP \" --log-macdecode --log-tcp-sequence --log-tcp-options --log-ip-options\n"
		            "-A logdrop -j DROP\n"
		            ":logreject - [0:0]\n"
		            "-A logreject %s -j LOG --log-prefix \"REJECT \" --log-macdecode --log-tcp-sequence --log-tcp-options --log-ip-options\n"
		            "-A logreject -p tcp -j REJECT --reject-with tcp-reset\n",
		            limit, limit);

	if ((*chain_in_accept == 'l') || (*chain_out_accept == 'l'))
		ip46t_write(ipv6_enabled,
		            ":logaccept - [0:0]\n"
		            "-A logaccept -m state --state NEW %s -j LOG --log-prefix \"ACCEPT \" --log-macdecode --log-tcp-sequence --log-tcp-options --log-ip-options\n"
		            "-A logaccept -j ACCEPT\n",
		            limit);
}

#ifdef TCONFIG_IPV6
static void filter6_input(void)
{
	char s[128];
	char t[512];
	char *en;
	char *sec;
	char *hit;
	int i;
	unsigned int n;
	char *p, *c;

	/* RFC-4890, sec. 4.4.1 */
	const int allowed_local_icmpv6[] = { 130, 131, 132, 133, 134, 135, 136, 141, 142, 143, 148, 149, 151, 152, 153 };

	ip6t_write("-A INPUT -m rt --rt-type 0 -j %s\n"
	           /* "-A INPUT -m state --state INVALID -j DROP\n" */
	           "-A INPUT -m state --state RELATED,ESTABLISHED -j ACCEPT\n",
	           chain_in_drop);

	modprobe("xt_length");
	ip6t_write("-A INPUT -p ipv6-nonxt -m length --length 40 -j ACCEPT\n");

	strlcpy(s, nvram_safe_get("ne_shlimit"), sizeof(s));
	if ((vstrsep(s, ",", &en, &hit, &sec) == 3) && ((n = atoi(en) & 3) != 0)) {
		modprobe("xt_recent");

		ip6t_write("-N shlimit\n"
		           "-A shlimit -m recent --set --name shlimit\n"
		           "-A shlimit -m recent --update --hitcount %d --seconds %s --name shlimit -j %s\n",
		           atoi(hit) + 1, sec, chain_in_drop);

		if (n & 1) {
			ip6t_write("-A INPUT -p tcp --dport %s -m state --state NEW -j shlimit\n", nvram_safe_get("sshd_port"));
			if (nvram_get_int("sshd_remote") && nvram_invmatch("sshd_rport", nvram_safe_get("sshd_port")))
				ip6t_write("-A INPUT -p tcp --dport %s -m state --state NEW -j shlimit\n", nvram_safe_get("sshd_rport"));
		}
		if (n & 2)
			ip6t_write("-A INPUT -p tcp --dport %s -m state --state NEW -j shlimit\n", nvram_safe_get("telnetd_port"));
	}

	/* Protect against brute force on port defined for remote GUI access */
	if (remotemanage && nvram_get_int("http_wanport_bfm")) {
		modprobe("xt_recent");

		ip6t_write("-N wwwlimit\n"
		           "-A wwwlimit -m recent --set --name www\n"
		           "-A wwwlimit -m recent --update --hitcount 20 --seconds 3 --name www -j %s\n",
		           chain_in_drop);

#ifdef TCONFIG_DMZ
		if (dmz_remote_access())
			ip6t_write("-A INPUT -p tcp --dport %d -m state --state NEW -j wwwlimit\n", web_lanport);
		else
#endif
			ip6t_write("-A INPUT -p tcp --dport %s -m state --state NEW -j wwwlimit\n", nvram_safe_get("http_wanport"));
	}

#ifdef TCONFIG_FTP
	strlcpy(s, nvram_safe_get("ftp_limit"), sizeof(s));
	if ((vstrsep(s, ",", &en, &hit, &sec) == 3) && (atoi(en)) && (nvram_get_int("ftp_enable") == 1)) {
		modprobe("xt_recent");

		ip6t_write("-N ftplimit\n"
		           "-A ftplimit -m recent --set --name ftp\n"
		           "-A ftplimit -m recent --update --hitcount %d --seconds %s --name ftp -j %s\n",
		           atoi(hit) + 1, sec, chain_in_drop);
	}
#endif /* TCONFIG_FTP */

	ip6t_write("-A INPUT -i lo -j ACCEPT\n"
	           "-A INPUT -i %s -j ACCEPT\n", /* anything coming from LAN */
	           lanface[0]);

	for (i = 1; i < BRIDGE_COUNT; i++) {
		if (strcmp(lanface[i], "") != 0)
			ip6t_write("-A INPUT -i %s -j ACCEPT\n", lanface[i]);
	}

	switch (get_ipv6_service()) {
	case IPV6_ANYCAST_6TO4:
	case IPV6_NATIVE_DHCP:
		/* allow responses from the dhcpv6 server (Port 547) to the client (Port 546) */
		ip6t_write("-A INPUT -p udp --sport 547 --dport 546 -j %s\n", chain_in_accept);
		break;
	}

	/* ICMPv6 rules */
	for (n = 0; n < sizeof(allowed_icmpv6)/sizeof(int); n++) {
		if ((allowed_icmpv6[n] == 128) && !nvram_get_int("block_wan")) /* ratelimit ipv6 ping */
			ip6t_write("-A INPUT -p ipv6-icmp --icmpv6-type %i -m limit --limit 5/s -j %s\n", allowed_icmpv6[n], chain_in_accept);
		else
			ip6t_write("-A INPUT -p ipv6-icmp --icmpv6-type %i -j %s\n", allowed_icmpv6[n], chain_in_accept);
	}
	for (n = 0; n < sizeof(allowed_local_icmpv6)/sizeof(int); n++) {
		ip6t_write("-A INPUT -p ipv6-icmp --icmpv6-type %i -j %s\n", allowed_local_icmpv6[n], chain_in_accept);
	}

	/* Remote Managment */
	strlcpy(t, nvram_safe_get("rmgt_sip"), sizeof(t));
	p = t;
	do {
		if ((c = strchr(p, ',')) != NULL)
			*c = 0;

		if (ip6t_source(p, s, "remote management", NULL)) {

			if (remotemanage)
				ip6t_write("-A INPUT -p tcp %s --dport %s -j %s\n", s, nvram_safe_get("http_wanport"), chain_in_accept);

			if (nvram_get_int("sshd_remote"))
				ip6t_write("-A INPUT -p tcp %s --dport %s -j %s\n", s, nvram_safe_get("sshd_rport"), chain_in_accept);
		}

		if (!c) break;
		p = c + 1;
	} while (*p);

	/* default policy: DROP */
}
#endif /* TCONFIG_IPV6 */

static void filter_table(void)
{
	ip46t_write(ipv6_enabled,
	            "*filter\n"
	            ":INPUT DROP [0:0]\n"
	            ":OUTPUT ACCEPT [0:0]\n");

	filter_log();

	filter_input();
#ifdef TCONFIG_IPV6
	if (ipv6_enabled) {
		filter6_input();
		ip6t_write("-A OUTPUT -m rt --rt-type 0 -j %s\n", chain_in_drop);
	}
#endif

#ifdef TCONFIG_PPTPD
	/* Add for pptp client */
	pptpc_firewall("OUTPUT", "", ipt_write);
#endif

	ip46t_write(ipv6_enabled, ":FORWARD DROP [0:0]\n");
	filter_forward();
	ip46t_write(ipv6_enabled, "COMMIT\n");
}

int start_firewall(void)
{
	DIR *dir;
	struct dirent *dirent;
	char s[64], buf[16];
	char *c;
	char *wanface[MWAN_MAX];
	int n, enable_rp_filter;
#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
	int ks_lockfd, ks_restore_ok = 1;
#endif
	unsigned int mwan;
	int wanproto;
	char *iptrestore_argv[] = { "iptables-restore", (char *)ipt_fname, NULL };
#ifdef TCONFIG_IPV6
	char *ip6trestore_argv[] = { "ip6tables-restore", (char *)ip6t_fname, NULL };
#endif

#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
	/*
	 * Kernel lock shared with ks_helper.sh: never allow FQDN rule updates
	 * to overlap the complete firewall rebuild. A dead process releases it
	 * The shell helper invokes the built-in BusyBox flock applet
	 */
	ks_lockfd = open("/var/run/ks-firewall.guard", O_RDWR | O_CREAT, 0600);
	/* No O_CLOEXEC: some supported firmware kernels are old */
	if (ks_lockfd >= 0 && fcntl(ks_lockfd, F_SETFD, FD_CLOEXEC) != 0) {
		close(ks_lockfd);
		ks_lockfd = -1;
	}
	if (ks_lockfd < 0 || flock(ks_lockfd, LOCK_EX) != 0) {
		syslog(LOG_ERR, "Kill-Switch: cannot obtain ks-firewall.guard");
		if (ks_lockfd >= 0)
			close(ks_lockfd);

		return 0;
	}
	/* Old instances cannot modify the new generation after this point */
	killall("ks_helper.sh", SIGTERM);
#endif

	simple_lock("firewall");
	simple_lock("restrictions");

	mwan_count = mwan_active_num();
	memset(wanup, 0, sizeof(wanup));
	memset(wanfaces, 0, sizeof(wanfaces));

	for (mwan = 1; mwan <= mwan_count; mwan++) {
		get_wan_prefix(mwan, s, sizeof(s));
		wanup[mwan - 1] = check_wanup(s);
	}

	ipv6_enabled = ipv6_enabled();

#ifdef TOMATO64
	/*
	 * Hand the quota counters to disk and drop the live bandwidth rules
	 * before anything is generated - the ids they hold would otherwise make
	 * iptables-restore reject the whole mangle table. See quotas.c.
	 */
	quotas_pre_restore();
#endif /* TOMATO64 */

	/* NAT performance tweaks
	 * These values can be overriden later if needed via firewall script
	 */
	f_write_procsysnet("core/netdev_max_backlog", "2048");
	f_write_procsysnet("core/somaxconn", "1024");
	f_write_procsysnet("ipv4/tcp_max_syn_backlog", "1024");
	f_write_procsysnet("ipv4/neigh/default/gc_thresh1", "1");
	f_write_procsysnet("ipv4/neigh/default/gc_thresh2", "2048");
	f_write_procsysnet("ipv4/neigh/default/gc_thresh3", "4096");
#ifdef TCONFIG_IPV6
	if (ipv6_enabled) {
		f_write_procsysnet("ipv6/neigh/default/gc_thresh1", "1");
		f_write_procsysnet("ipv6/neigh/default/gc_thresh2", "2048");
		f_write_procsysnet("ipv6/neigh/default/gc_thresh3", "4096");
	}
#endif

	if (nvram_get_int("fw_nat_tuning") > 0) {
		f_write_procsysnet("core/netdev_max_backlog", "3072");
		f_write_procsysnet("core/somaxconn", "3072");
	}

	/* Medium buffers */
	if (nvram_get_int("fw_nat_tuning") == 1) {
		f_write_procsysnet("ipv4/tcp_max_syn_backlog", "4096");
		f_write_procsysnet("core/rmem_default", "262144");
		f_write_procsysnet("core/rmem_max", "262144");
		f_write_procsysnet("core/wmem_default", "262144");
		f_write_procsysnet("core/wmem_max", "262144");
		f_write_procsysnet("ipv4/tcp_rmem", "4096 131072 262144");
		f_write_procsysnet("ipv4/tcp_wmem", "4096 131072 262144");
		f_write_procsysnet("ipv4/udp_mem", "32768 131072 262144");
	}

	/* Large buffers */
	if (nvram_get_int("fw_nat_tuning") == 2) {
		f_write_procsysnet("ipv4/tcp_max_syn_backlog", "8192");
		f_write_procsysnet("core/rmem_default", "1040384");
		f_write_procsysnet("core/rmem_max", "1040384");
		f_write_procsysnet("core/wmem_default", "1040384");
		f_write_procsysnet("core/wmem_max", "1040384");
		f_write_procsysnet("ipv4/tcp_rmem", "8192 131072 992000");
		f_write_procsysnet("ipv4/tcp_wmem", "8192 131072 992000");
		f_write_procsysnet("ipv4/udp_mem", "122880 520192 992000");
	}

	f_write_procsysnet("ipv4/tcp_fin_timeout", "30");
	f_write_procsysnet("ipv4/tcp_keepalive_time", "1800");
	f_write_procsysnet("ipv4/tcp_keepalive_intvl", "24");
	f_write_procsysnet("ipv4/tcp_keepalive_probes", "3");
	f_write_procsysnet("ipv4/tcp_retries2", "5");
	f_write_procsysnet("ipv4/tcp_syn_retries", "3");
	f_write_procsysnet("ipv4/tcp_synack_retries", "3");
	f_write_procsysnet("ipv4/tcp_tw_recycle", "0"); /* Do not use tcp_tw_recycle=1 any more because this creates issues with dropped packets since kernel 4.12 */
	f_write_procsysnet("ipv4/tcp_tw_reuse", "1");

	/* DoS-related tweaks */
	f_write_procsysnet("ipv4/icmp_ignore_bogus_error_responses", "1");
	f_write_procsysnet("ipv4/icmp_echo_ignore_broadcasts", "1");
	f_write_procsysnet("ipv4/tcp_rfc1337", "1");
	f_write_procsysnet("ipv4/ip_local_port_range", "1024 65535");
	f_write_procsysnet("ipv4/tcp_syncookies", (nvram_get_int("ne_syncookies") ? "1" : "0"));

	wanproto = get_wan_proto();
	f_write_procsysnet("ipv4/ip_dynaddr", ((wanproto == WP_DISABLED) || (wanproto == WP_STATIC)) ? "0" : "1");

	/* Force IGMPv2 if enabled via GUI (advanced-routing.asp) */
	/* 0 - (default) No enforcement of a IGMP version, IGMPv1/v2 fallback allowed. Will back to IGMPv3 mode again if all IGMPv1/v2 Querier Present timer expires. */
	f_write_procsysnet("ipv4/conf/default/force_igmp_version", (nvram_match("force_igmpv2", "1") ? "2" : "0"));
	f_write_procsysnet("ipv4/conf/all/force_igmp_version", (nvram_match("force_igmpv2", "1") ? "2" : "0"));

	/* Reduce and flush the route cache to ensure a more synchronous load balancing across multiwan */
	if (nvram_get_int("mwan_tune_gc")) {
		f_write_procsysnet("ipv4/route/flush", "1"); /* flush routing cache */
		f_write_procsysnet("ipv4/route/gc_elasticity", "1");
		f_write_procsysnet("ipv4/route/gc_interval", "1");
		f_write_procsysnet("ipv4/route/gc_min_interval_ms", "20");
		f_write_procsysnet("ipv4/route/gc_thresh", "1");
		f_write_procsysnet("ipv4/route/gc_timeout", "1");
#ifndef TCONFIG_BCMARM
		f_write_procsysnet("ipv4/route/max_delay", "1");
		f_write_procsysnet("ipv4/route/min_delay", "0");
		f_write_procsysnet("ipv4/route/secret_interval", "1");
#endif
	}
	else { /* back to std values */
		f_write_procsysnet("ipv4/route/gc_elasticity", "8");
		f_write_procsysnet("ipv4/route/gc_interval", "60");
		f_write_procsysnet("ipv4/route/gc_min_interval_ms", "500");
		f_write_procsysnet("ipv4/route/gc_timeout", "300");
#ifdef TCONFIG_BCMARM
		f_write_procsysnet("ipv4/route/gc_thresh", "2048");
#else
		f_write_procsysnet("ipv4/route/gc_thresh", "1024");
		f_write_procsysnet("ipv4/route/max_delay", "10");
		f_write_procsysnet("ipv4/route/min_delay", "2");
		f_write_procsysnet("ipv4/route/secret_interval", "600");
#endif
	}

	enable_blackhole_detection();

	chains_log_detection();

	for (n = 0; n < BRIDGE_COUNT; n++) {
		strlcpy(lanface[n], bridge_nvram_get(n, "ifname", buf, sizeof(buf)), sizeof(lanface[n]));
		strlcpy(lanaddr[n], bridge_nvram_get(n, "ipaddr", buf, sizeof(buf)), sizeof(lanaddr[n]));
		strlcpy(lanmask[n], bridge_nvram_get(n, "netmask", buf, sizeof(buf)), sizeof(lanmask[n]));
	}

	for (mwan = 1; mwan <= mwan_count; mwan++) {
		get_wan_prefix(mwan, buf, sizeof(buf));
		memcpy(&wanfaces[mwan - 1], get_wanfaces(buf), sizeof(wanfaces[mwan - 1]));
		wanface[mwan - 1] = wanfaces[mwan - 1].iface[0].name;
	}

#ifdef TCONFIG_IPV6
	strlcpy(wan6face, get_wan6face(), sizeof(wan6face));
#endif

	can_enable_fastnat = 1;

	/*
		block obviously spoofed IP addresses

		rp_filter - BOOLEAN
			1 - do source validation by reversed path, as specified in RFC1812
			    Recommended option for single homed hosts and stub network
			    routers. Could cause troubles for complicated (not loop free)
			    networks running a slow unreliable protocol (sort of RIP),
			    or using static routes.
			0 - No source validation.
	*/
	if ((dir = opendir("/proc/sys/net/ipv4/conf")) != NULL) {
		while ((dirent = readdir(dir)) != NULL) {
			if ((strcmp(dirent->d_name, ".") == 0) || (strcmp(dirent->d_name, "..") == 0))
				continue;

			snprintf(s, sizeof(s), "/proc/sys/net/ipv4/conf/%.29s/rp_filter", dirent->d_name);
			enable_rp_filter = 1;

			for (mwan = 1; mwan <= mwan_count; mwan++) {
				snprintf(buf, sizeof(buf), (mwan == 1 ? "wan_ifname" : "wan%u_ifname"), mwan);
				c = nvram_safe_get(buf);

				/* mcast needs rp filter to be turned off only for non default iface */
				if (!(nvram_match("multicast_pass", "1") || nvram_match("udpxy_enable", "1")) || (strcmp(wanface[mwan - 1], c) == 0))
					c = NULL;

				/* in gateway mode, rp_filter blocks pbr */
				if ((c != NULL && strcmp(dirent->d_name, c) == 0) || (strcmp(dirent->d_name, wanface[mwan - 1]) == 0)) {
					enable_rp_filter = 0;
					break;
				}
			}

			f_write_string(s, (enable_rp_filter == 1 ? "1" : "0"), 0, 0);
		}
		closedir(dir);
	}
	f_write_procsysnet("ipv4/conf/default/rp_filter", "1");
	f_write_procsysnet("ipv4/conf/all/rp_filter", "0");

	/* Remote management */
	remotemanage = 0;

	if (nvram_match("remote_management", "1") && nvram_invmatch("http_wanport", "") && nvram_invmatch("http_wanport", "0"))
		remotemanage = 1;

	if (nvram_match("remote_mgt_https", "1")) {
		web_lanport = nvram_get_int("https_lanport");
		if (web_lanport <= 0)
			web_lanport = 443;
	}
	else {
		web_lanport = nvram_get_int("http_lanport");
		if (web_lanport <= 0)
			web_lanport = 80;
	}

	if ((ipt_file = fopen(ipt_fname, "w")) == NULL) {
		notice_set("iptables", "Unable to create iptables restore file!");
		simple_unlock("firewall");
		simple_unlock("restrictions");
#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
		close(ks_lockfd);
#endif
		return 0;
	}

#ifdef TCONFIG_IPV6
	if (ipv6_enabled) {
		if ((ip6t_file = fopen(ip6t_fname, "w")) == NULL) {
			notice_set("ip6tables", "Unable to create ip6tables restore file!");
			fclose(ipt_file);
			ipt_file = NULL;
			simple_unlock("firewall");
			simple_unlock("restrictions");
#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
			close(ks_lockfd);
#endif
			return 0;
		}
#ifndef TOMATO64
		modprobe("nf_conntrack_ipv6");
#endif /* TOMATO64 */
		modprobe("ip6t_REJECT");
	}
#endif

#ifdef TCONFIG_BCMARM
	/* do not load IMQ modules */
#else
	modprobe("imq");
	modprobe("xt_IMQ");
#endif

#ifdef TOMATO64
	raw_table();
#endif /* TOMATO64 */
	mangle_table();
	nat_table();
	filter_table();

	fclose(ipt_file);
	ipt_file = NULL;

#ifdef TCONFIG_IPV6
	if (ipv6_enabled)
		fclose(ip6t_file);

	ip6t_file = NULL;
#endif

#ifdef DEBUG_IPTFILE
	if (debug_only) {
		simple_unlock("firewall");
		simple_unlock("restrictions");
#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
		kill_switch_discard_staged();
		close(ks_lockfd);
#endif
		return 0;
	}
#endif

	save_webmon();

#ifdef TCONFIG_UPNP
	if (nvram_get_int("upnp_enable") & 3) {
		f_write("/etc/upnp/save", NULL, 0, 0, 0);
		if (killall("miniupnpd", SIGUSR2) == 0)
			f_wait_notexists("/etc/upnp/save", 5);
	}
#endif /* TCONFIG_UPNP */

	/* Quite a few functions will blindly attempt to manipulate iptables, colliding with us.
	 * Retry a few times with increasing wait time to resolve collision.
	 */
	notice_set("iptables", "");
	for (n = 1; n < 4; n++) {
		if (_eval(iptrestore_argv, ">/var/notice/iptables", 0, NULL) == 0) {
			led(LED_DIAG, LED_OFF);
			notice_set("iptables", "");
			n = 4;
		}
		else {
			if (nvram_match("cstats_enable", "1"))
				ipt_account_cleanup();

			syslog(LOG_INFO, "iptables-restore failed - retrying in %d secs...", n*n);
			sleep(n * n);
		}
	}
	if (n < 5) {
#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
		ks_restore_ok = 0;
#endif
		snprintf(s, sizeof(s), "%s.error", ipt_fname);
		rename(ipt_fname, s);
		syslog(LOG_CRIT, "Error while loading rules. See %s file.", s);
		led(LED_DIAG, LED_ON);
	}

#ifdef TCONFIG_IPV6
	if (ipv6_enabled) {
		/* Quite a few functions will blindly attempt to manipulate iptables, colliding with us.
		 * Retry a few times with increasing wait time to resolve collision.
		 */
		notice_set("ip6tables", "");
		for (n = 1; n < 4; n++) {
			if (_eval(ip6trestore_argv, ">/var/notice/ip6tables", 0, NULL) == 0) {
				notice_set("ip6tables", "");
				n = 4;
			}
			else {
				syslog(LOG_INFO, "ip6tables-restore failed - retrying in %d secs...", n*n);
				sleep(n * n);
			}
		}
		if (n < 5) {
#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
			ks_restore_ok = 0;
#endif
			snprintf(s, sizeof(s), "%s.error", ip6t_fname);
			rename(ip6t_fname, s);
			syslog(LOG_CRIT, "Error while loading rules. See %s file.", s);
			led(LED_DIAG, LED_ON);
		}
	}
	else {
		eval("ip6tables", "-F");
		eval("ip6tables", "-t", "mangle", "-F");
	}
#endif

#ifdef TCONFIG_UPNP
	if (nvram_get_int("upnp_enable") & 3) {
		f_write("/etc/upnp/load", NULL, 0, 0, 0);
		killall("miniupnpd", SIGUSR2);
	}
#endif /* TCONFIG_UPNP */

	simple_unlock("restrictions");
	sched_restrictions();
	enable_ip_forward();

#ifdef TCONFIG_DMZ
	led(LED_DMZ, dmz_dst(NULL, 0));
#endif

#ifdef TCONFIG_IPV6
#ifndef TOMATO64
	modprobe_r("nf_conntrack_ipv6");
	modprobe_r("ip6t_LOG");
#endif /* TOMATO64 */
	modprobe_r("ip6t_REJECT");
#endif

#ifndef TOMATO64
#ifdef TCONFIG_L7
	modprobe_r("xt_layer7");
#endif
#else
	modprobe_r("xt_ndpi");
#endif /* TOMATO64 */
	modprobe_r("xt_recent");
	modprobe_r("xt_HL");
	modprobe_r("xt_length");
#ifdef TCONFIG_BCMARM
	modprobe_r("ipt_web");
#ifndef TOMATO64
	modprobe_r("ipt_webmon");
#else /* TOMATO64 */
	modprobe_r("xt_webmon");
#endif /* TOMATO64 */
#else
	modprobe_r("xt_web");
	modprobe_r("xt_webmon");
#endif
	modprobe_r("xt_dscp");
#ifndef TOMATO64
	modprobe_r("ipt_ipp2p");
#endif /* TOMATO64 */

	unlink("/var/webmon/domain");
	unlink("/var/webmon/search");

	/* The following run_*_firewall_script() scripts handle their own locking */
	simple_unlock("firewall");

#ifdef TOMATO64_HAS_BRIDGER
	/* advanced-firewall.asp saves with firewall-restart; pick up bridger_enable */
	start_bridger();
#endif /* TOMATO64_HAS_BRIDGER */

#ifdef TOMATO64
	/* rules exist now, so saved quota usage can be pushed back into them */
	start_quotas();
#endif /* TOMATO64 */

#ifdef TCONFIG_PPTPD
	run_pptpd_firewall_script();
#endif

#ifdef TCONFIG_FTP
	run_ftpd_firewall_script();
#endif

#ifdef TCONFIG_NGINX
	/* Web Server WAN access */
	run_nginx_firewall_script();
#endif

#ifdef TCONFIG_BT
	/* Open BT port/GUI WAN access */
	run_bt_firewall_script();
#endif

#ifdef TOMATO64
#ifdef TCONFIG_DOCKER
	/* fill the Docker chains from the last known container list (no call to dockerd) */
	if (nvram_get_int("docker_enable"))
		docker_fw_apply(0);
#endif /* TCONFIG_DOCKER */
#endif /* TOMATO64 */

#ifdef TCONFIG_OPENVPN
	run_vpn_firewall_scripts("ovpn");
#endif

#ifdef TCONFIG_TINC
	run_tinc_firewall_script();
#endif

#ifdef TCONFIG_WIREGUARD
	run_vpn_firewall_scripts("wg");
#endif

	/* Re-acquire the firewall lock for the remainder of start_firewall */
	simple_lock("firewall");

	fix_chain_in_drop();

	run_nvscript("script_fire", NULL, 1);

	allow_fastnat("firewall", can_enable_fastnat);
	try_enabling_fastnat();

#ifdef TOMATO64
	system("/usr/bin/packet-steering");
#endif /* TOMATO64 */

#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
	/* Generate state only after restore and user firewall scripts have finished */
	kill_switch_commit(ks_restore_ok);
#endif
	simple_unlock("firewall");

#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
	close(ks_lockfd);
	kill_switch_activate();
#endif

	return 0;
}

int stop_firewall(void)
{
	led(LED_DMZ, LED_OFF);
	return 0;
}

#ifdef DEBUG_IPTFILE
void create_test_iptfile(void)
{
	debug_only = 1;
	start_firewall();
	debug_only = 0;
}
#endif
