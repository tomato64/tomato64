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
 * Copyright 2005, Broadcom Corporation
 * All Rights Reserved.
 *
 * THIS SOFTWARE IS OFFERED "AS IS", AND BROADCOM GRANTS NO WARRANTIES OF ANY
 * KIND, EXPRESS OR IMPLIED, BY STATUTE, COMMUNICATION OR OTHERWISE. BROADCOM
 * SPECIFICALLY DISCLAIMS ANY IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS
 * FOR A SPECIFIC PURPOSE OR NONINFRINGEMENT CONCERNING THIS SOFTWARE.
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
#include <defaults.h>

#ifndef TCONFIG_BCMARM
 #include <sys/time.h>
#endif
#include <wlutils.h>

#ifdef TOMATO64
#include <sys/time.h>
#include <sys/stat.h>
#endif /* TOMATO64 */

/* needed by logmsg() */
#define LOGMSG_DISABLE		DISABLE_SYSLOG_OSM
#define LOGMSG_NVDEBUG		"services_debug"


#ifdef TCONFIG_ADBLOCK
const char adblockexe[]    = "/usr/sbin/adblock";
#endif
#ifdef TCONFIG_UPNP
const char upnppath[]      = "/etc/upnp";
const char upnpcfg[]       = "/etc/upnp/config";
const char upnpcfgalt[]    = "/etc/upnp/config.alt";
const char upnpcfgcustom[] = "/etc/upnp/config.custom";
#endif /* TCONFIG_UPNP */
const char igmpcfg[]       = "/etc/igmp.conf";
#ifdef TCONFIG_ZEBRA
const char zebracfg[]      = "/etc/zebra.conf";
const char ripdcfg[]       = "/etc/ripd.conf";
#endif
#ifdef TCONFIG_MDNS
const char avahicfgpath[]  = "/etc/avahi";
const char avahicfg[]      = "avahi-daemon.conf";
const char avahisrvpath[]  = "/etc/avahi/services";
const char avahicfgalt[]   = "/etc/avahi/avahi-daemon_alt.conf";
#endif /* TCONFIG_MDNS */

/* Pop an alarm to recheck pids in 500 msec */
static const struct itimerval pop_tv = { {0, 0}, {0, 500 * 1000} };
/* Pop an alarm to reap zombies */
static const struct itimerval zombie_tv = { {0, 0}, {307, 0} };
static pid_t pid_crond = -1;
static pid_t pid_hotplug2 = -1;
static pid_t pid_igmp = -1;
static pid_t pid_ntpd = -1;
#ifdef TCONFIG_FANCTRL
static pid_t pid_phy_tempsense = -1;
#endif

/*
 * Port Health
 * - Managed via cron (cru)
 * - Script installed at: /usr/sbin/porthealth.sh
 * - Settings in nvram: porthealth_cfg
 *   Format: enable=1,mode=monitor,max=10,hold=180,cache=900,if=l
 */
#ifndef TOMATO64
#ifdef TCONFIG_BCMARM
static void stop_porthealth(void)
{
	/* remove cron job if present */
	eval("cru", "d", "porthealth");
}

static void start_porthealth(void)
{
	char cfgbuf[256];
	char sched[256];
	char mode[16];
	char ift[4];
	char *p;
	char *tok;
	char *eq;
	char *k;
	char *v;
	int enable = 0;
	int max_i = 10;
	int hold_i = 180;
	int cache_i = 900;
	const char *cfg;

	stop_porthealth();

	cfg = nvram_safe_get("porthealth_cfg");
	if ((cfg == NULL) || (cfg[0] == '\0'))
		return;

	strlcpy(cfgbuf, cfg, sizeof(cfgbuf));
	strlcpy(mode, "monitor", sizeof(mode));
	strlcpy(ift, "l", sizeof(ift));

	for (p = cfgbuf; (tok = strsep(&p, ",")) != NULL; ) {
		/* trim leading spaces */
		while (*tok == ' ' || *tok == '\t') tok++;
		if (*tok == '\0') continue;
		eq = strchr(tok, '=');
		if (eq == NULL) continue;
		*eq++ = '\0';
		k = tok;
		v = eq;
		/* trim trailing spaces in key */
		{
			char *end = k + strlen(k);
			while (end > k && (end[-1] == ' ' || end[-1] == '\t')) *--end = '\0';
		}
		while (*v == ' ' || *v == '\t') v++;

		if (strcmp(k, "enable") == 0) {
			enable = atoi(v);
		}
		else if (strcmp(k, "mode") == 0) {
			strlcpy(mode, v, sizeof(mode));
		}
		else if (strcmp(k, "if") == 0) {
			strlcpy(ift, v, sizeof(ift));
		}
		else if (strcmp(k, "max") == 0) {
			max_i = atoi(v);
		}
		else if (strcmp(k, "hold") == 0) {
			hold_i = atoi(v);
		}
		else if (strcmp(k, "cache") == 0) {
			cache_i = atoi(v);
		}
	}

	if (enable != 1)
		return;

	if ((strcmp(mode, "monitor") != 0) && (strcmp(mode, "recover") != 0) && (strcmp(mode, "disable") != 0))
		strlcpy(mode, "monitor", sizeof(mode));

	if ((strcmp(ift, "l") != 0) && (strcmp(ift, "w") != 0) && (strcmp(ift, "a") != 0))
		strlcpy(ift, "l", sizeof(ift));

	if (max_i < 1) max_i = 1;
	if (max_i > 100000) max_i = 100000;
	if (hold_i < 1) hold_i = 1;
	if (hold_i > 86400) hold_i = 86400;
	if (cache_i < 0) cache_i = 0;
	if (cache_i > 86400) cache_i = 86400;

	/* Run every minute; script is designed to be fast in monitor mode */
	snprintf(sched, sizeof(sched), "* * * * * /usr/sbin/porthealth.sh %s max=%d hold=%d cache=%d if=%s", mode, max_i, hold_i, cache_i, ift);
	eval("cru", "a", "porthealth", sched);
}
#endif
#endif /* TOMATO64 */

void add_rstats_defaults(void)
{
	struct nvram_tuple *t;

	/* Restore defaults if necessary */
	for (t = rstats_defaults; t->name; t++) {
		if (!nvram_get(t->name)) { /* check existence */
			nvram_set(t->name, t->value);
		}
	}
}

void del_rstats_defaults(void)
{
	if (nvram_match("rstats_enable", "0")) {
		struct nvram_tuple *t;

		/* remove defaults if NOT necessary (only keep "xyz_enable" nv var.) */
		for (t = rstats_defaults; t->name; t++) {
			nvram_unset(t->name);
		}
	}
}

void add_cstats_defaults(void)
{
	struct nvram_tuple *t;

	/* Restore defaults if necessary */
	for (t = cstats_defaults; t->name; t++) {
		if (!nvram_get(t->name)) { /* check existence */
			nvram_set(t->name, t->value);
		}
	}
}

void del_cstats_defaults(void)
{
	if (nvram_match("cstats_enable", "0")) {
		struct nvram_tuple *t;

		/* remove defaults if NOT necessary (only keep "xyz_enable" nv var.) */
		for (t = cstats_defaults; t->name; t++) {
			nvram_unset(t->name);
		}
	}
}

#ifdef TCONFIG_FTP
void add_ftp_defaults(void)
{
	struct nvram_tuple *t;

	/* Restore defaults if necessary */
	for (t = ftp_defaults; t->name; t++) {
		if (!nvram_get(t->name)) { /* check existence */
			nvram_set(t->name, t->value);
		}
	}
}

void del_ftp_defaults(void)
{
	if (nvram_match("ftp_enable", "0")) {
		struct nvram_tuple *t;

		/* remove defaults if NOT necessary (only keep "xyz_enable" nv var.) */
		for (t = ftp_defaults; t->name; t++) {
			nvram_unset(t->name);
		}
	}
}
#endif /* TCONFIG_FTP */

#ifdef TCONFIG_SNMP
void add_snmp_defaults(void)
{
	struct nvram_tuple *t;

	/* Restore defaults if necessary */
	for (t = snmp_defaults; t->name; t++) {
		if (!nvram_get(t->name)) { /* check existence */
			nvram_set(t->name, t->value);
		}
	}
}

void del_snmp_defaults(void)
{
	if (nvram_match("snmp_enable", "0")) {
		struct nvram_tuple *t;

		/* remove defaults if NOT necessary (only keep "xyz_enable" nv var.) */
		for (t = snmp_defaults; t->name; t++) {
			nvram_unset(t->name);
		}
	}
}
#endif /* TCONFIG_SNMP */

#ifdef TCONFIG_UPNP
void add_upnp_defaults(void)
{
	struct nvram_tuple *t;

	/* Restore defaults if necessary */
	for (t = upnp_defaults; t->name; t++) {
		if (!nvram_get(t->name)) { /* check existence */
			nvram_set(t->name, t->value);
		}
	}
}

void del_upnp_defaults(void)
{
	if (nvram_match("upnp_enable", "0")) {
		struct nvram_tuple *t;

		/* remove defaults if NOT necessary (only keep "xyz_enable" nv var.) */
		for (t = upnp_defaults; t->name; t++) {
			nvram_unset(t->name);
		}
	}
}
#endif /* TCONFIG_UPNP */

#ifdef TCONFIG_BCMBSD
void add_bsd_defaults(void)
{
	struct nvram_tuple *t;

	/* Restore defaults if necessary */
	for (t = bsd_defaults; t->name; t++) {
		if (!nvram_get(t->name)) { /* check existence */
			nvram_set(t->name, t->value);
		}
	}
}

void del_bsd_defaults(void)
{
	if (nvram_match("smart_connect_x", "0")) {
		struct nvram_tuple *t;

		/* remove defaults if NOT necessary (only keep "xyz_enable" nv var.) */
		for (t = bsd_defaults; t->name; t++) {
			nvram_unset(t->name);
		}
	}
}
#endif /* TCONFIG_BCMBSD */

void restart_firewall(void)
{
	stop_firewall();
	start_firewall();
}

#ifdef TCONFIG_DNSCRYPT
static void start_dnscrypt_instance(const char *dnscrypt_local, const char *dnscrypt_resolv)
{
	dnscrypt_saved_t saved;
	char *argv[20];
	int argc;

	argc = 0;
	argv[argc++] = "dnscrypt-proxy";
	argv[argc++] = "-d";

	if (nvram_get_int("dnscrypt_ephemeral_keys"))
		argv[argc++] = "-E";

	argv[argc++] = "-a";
	argv[argc++] = (char *)dnscrypt_local;
	argv[argc++] = "-m";
	argv[argc++] = nvram_safe_get("dnscrypt_log");

	if (nvram_get_int("dnscrypt_manual")) {
		saved.provider = nvram_safe_get("dnscrypt_provider_name");
		saved.key = nvram_safe_get("dnscrypt_provider_key");
		saved.address = nvram_safe_get("dnscrypt_resolver_address");
	}
	else if (!strcmp(dnscrypt_resolv, DNSCRYPT_LIST_ALT) || !dnscrypt_saved(nvram_safe_get("dnscrypt_resolver"), &saved))
		saved.address = NULL;

	if (saved.address) {
		argv[argc++] = "-N";
		argv[argc++] = saved.provider;
		argv[argc++] = "-k";
		argv[argc++] = saved.key;
		argv[argc++] = "-r";
		argv[argc++] = saved.address;
	}
	else {
		argv[argc++] = "-R";
		argv[argc++] = nvram_safe_get("dnscrypt_resolver");
		argv[argc++] = "-L";
		argv[argc++] = (char *)dnscrypt_resolv;
	}

	if (nvram_get_int("dnsmasq_edns_size") < 1252) {
		argv[argc++] = "-e";
		argv[argc++] = nvram_safe_get("dnsmasq_edns_size");
	}

	argv[argc] = NULL;

	_eval(argv, NULL, 0, NULL);
}

void start_dnscrypt(void)
{
	char dnscrypt_local[30];
	const char *resolv;

	if (dns_backend_active() != DNS_BACKEND_DNSCRYPT)
		return;

	if (serialize_restart("dnscrypt-proxy", 1))
		return;

	resolv = dnscrypt_list_path();
	if (nvram_get_int("dnscrypt_update") && !nvram_get_int("dnscrypt_manual"))
		eval("cru", "a", "dnscrypt_update", "7,37 * * * * dnscrypt-update.sh");

	snprintf(dnscrypt_local, sizeof(dnscrypt_local), "127.0.0.1:%s", nvram_safe_get("dnscrypt_port"));
	start_dnscrypt_instance(dnscrypt_local, resolv);

#ifdef TCONFIG_IPV6
	if (get_ipv6_service()) { /* when ipv6 enabled */
		snprintf(dnscrypt_local, sizeof(dnscrypt_local), "::1:%s", nvram_safe_get("dnscrypt_port"));
		start_dnscrypt_instance(dnscrypt_local, resolv);
	}
#endif
}

void stop_dnscrypt(void)
{
	if (serialize_restart("dnscrypt-proxy", 0))
		return;

	eval("cru", "d", "dnscrypt_update");
	killall_tk_period_wait("dnscrypt-proxy", 50);
}
#endif /* TCONFIG_DNSCRYPT */

#ifdef TCONFIG_STUBBY
void start_stubby(void)
{
	const static char *stubby_conf = "/etc/stubby/stubby.yml";
	const static char *stubby_conf_alt = "/etc/stubby/stubby_alt.yml";
	const static char *stubby_conf_custom = "/etc/stubby/stubby_custom.yml";
	FILE *fp;
	char *nv, *nvp, *b;
	char *server, *tlsport, *hostname, *spkipin, *digest;
	int ntp_ready, port, dnssec, ret;
	union {
		struct in_addr addr4;
#ifdef TCONFIG_IPV6
		struct in6_addr addr6;
#endif
	} addr;

	if (dns_backend_active() != DNS_BACKEND_STUBBY)
		return;

	if (serialize_restart("stubby", 1))
		return;

	mkdir_if_none("/etc/stubby");


	/* alternative (user) configuration file */
	if (f_exists(stubby_conf_alt)) {
		eval("stubby", "-g", "-v", nvram_safe_get("stubby_log"), "-C", (char *)stubby_conf_alt);
		return;
	}

	/* custom configuration: use only this one, omit the other settings */
	if (strlen(nvram_safe_get("stubby_custom")) > 0) {
		if (f_write_string(stubby_conf_custom, nvram_safe_get("stubby_custom"), FW_NEWLINE, 0644) < 0) {
			logerr(__FUNCTION__, __LINE__, stubby_conf_custom);
			return;
		}

		eval("stubby", "-g", "-v", nvram_safe_get("stubby_log"), "-C", (char *)stubby_conf_custom);
		return;
	}

	if ((fp = fopen(stubby_conf, "w")) == NULL) {
		logerr(__FUNCTION__, __LINE__, stubby_conf);
		return;
	}

	ntp_ready = nvram_get_int("ntp_ready");
	dnssec = (nvram_get_int("dnssec_enable") && nvram_match("dnssec_method", "1"));

	/* basic & privacy settings */
	fprintf(fp, "appdata_dir: \"/var/lib/misc\"\n"
	            "resolution_type: GETDNS_RESOLUTION_STUB\n"
	            "dns_transport_list:\n"
	            "%s"
	            "tls_authentication: %s\n"
	            "tls_query_padding_blocksize: 128\n"
	            "edns_client_subnet_private: 1\n"
	            "%s"
	/* connection settings */
	            "idle_timeout: 5000\n"
	            "tls_connection_retries: 5\n"
	            "tls_backoff_time: 900\n"
	            "timeout: 2000\n"
	            "round_robin_upstreams: 1\n"
	            "tls_min_version: %s\n"
	/* listen address */
	            "listen_addresses:\n"
	            "  - 127.0.0.1@%s\n",
	            ntp_ready ? "  - GETDNS_TRANSPORT_TLS\n" : "  - GETDNS_TRANSPORT_UDP\n  - GETDNS_TRANSPORT_TCP\n",
	            ntp_ready ? "GETDNS_AUTHENTICATION_REQUIRED" : "GETDNS_AUTHENTICATION_NONE",
	            (ntp_ready && dnssec) ? "dnssec: GETDNS_EXTENSION_TRUE\ndnssec_trust_anchors: \"/etc/getdns-root.key\"\n" : "",
	            nvram_get_int("stubby_force_tls13") ? "GETDNS_TLS1_3" : "GETDNS_TLS1_2",
	            nvram_safe_get("stubby_port"));
#ifdef TCONFIG_IPV6
	if (get_ipv6_service()) /* when ipv6 enabled */
		fprintf(fp, "  - 0::1@%s\n", nvram_safe_get("stubby_port"));
#endif
	/* upstreams */
	fprintf(fp, "upstream_recursive_servers:\n");

	nv = nvp = strdup(nvram_safe_get("stubby_resolvers"));
	while (nvp && (b = strsep(&nvp, "<")) != NULL) {
		server = tlsport = hostname = spkipin = NULL;

		/* <server>port>hostname>[digest:]spkipin */
		if ((vstrsep(b, ">", &server, &tlsport, &hostname, &spkipin)) < 4)
			continue;

		/* check server, can be IPv4/IPv6 address */
		if (*server == '\0')
			continue;
		else if (inet_pton(AF_INET, server, &addr) <= 0
#ifdef TCONFIG_IPV6
		         && ((inet_pton(AF_INET6, server, &addr) <= 0) || (!ipv6_enabled()))
#endif
		)
			continue;

		/* check port, if specified */
		port = (*tlsport ? atoi(tlsport) : 0);
		if ((port < 0) || (port > 65535))
			continue;

		/* quoted/plain YAML fields must not escape into new directives */
		if ((*hostname && strpbrk(hostname, "\"\\\r\n")) || (*spkipin && strpbrk(spkipin, "\r\n")))
			continue;

		/* add server */
		fprintf(fp, "  - address_data: %s\n", server);
		if (port)
			fprintf(fp, "    tls_port: %d\n", port);
		if (*hostname)
			fprintf(fp, "    tls_auth_name: \"%s\"\n", hostname);
		if (*spkipin) {
			digest = strchr(spkipin, ':') ? strsep(&spkipin, ":") : "sha256";
			fprintf(fp, "    tls_pubkey_pinset:\n"
			            "      - digest: \"%s\"\n"
			            "        value: %s\n", digest, spkipin);
		}
	}
	if (nv)
		free(nv);

	fclose(fp);

	if (dnssec) {
		if (ntp_ready)
			logmsg(LOG_INFO, "stubby: DNSSEC enabled");
		else
			logmsg(LOG_INFO, "stubby: DNSSEC pending ntp sync");
	}

	ret = eval("stubby", "-g", "-v", nvram_safe_get("stubby_log"), "-C", (char *)stubby_conf);

	if (ret)
		logmsg(LOG_ERR, "starting stubby failed ...");
}

void stop_stubby(void)
{
	if (serialize_restart("stubby", 0))
		return;

	killall_tk_period_wait("stubby", 70);
	eval("rm", "-f", "/var/run/stubby.pid");
}
#endif /* TCONFIG_STUBBY */

#ifdef TCONFIG_MDNS
void generate_mdns_config(void)
{
	FILE *fp;
	char avahi_config[80], tmp[8];
	unsigned int i;
	unsigned int mwan_num = mwan_active_num();

	snprintf(avahi_config, sizeof(avahi_config), "%s/%s", avahicfgpath, avahicfg);

	/* generate avahi configuration file */
	if (!(fp = fopen(avahi_config, "w"))) {
		logerr(__FUNCTION__, __LINE__, avahi_config);
		return;
	}

	/* set [server] configuration */
	fprintf(fp, "[Server]\n"
	            "use-ipv4=yes\n"
	            "use-ipv6=%s\n"
	            "deny-interfaces=",
	            ipv6_enabled() ? "yes" : "no");

	for (i = 1; i <= mwan_num; i++) {
		get_wan_prefix(i, tmp, sizeof(tmp));
		if ((check_wanup(tmp)) || (i == 1))
			fprintf(fp, "%s%s", (i == 1 ? "" : ","), get_wanface(tmp));
	}

	fprintf(fp, "\n"
	            "ratelimit-interval-usec=1000000\n"
	            "ratelimit-burst=1000\n");

	/* set [publish] configuration */
	fprintf(fp, "\n[publish]\n"
	            "publish-hinfo=yes\n"
	            "publish-a-on-ipv6=no\n"
	            "publish-aaaa-on-ipv4=%s\n",
	            ipv6_enabled() ? "yes" : "no");

	/* set [reflector] configuration */
	fprintf(fp, "\n[reflector]\n");
	if (nvram_get_int("mdns_reflector"))
		fprintf(fp, "enable-reflector=yes\n");

	/* set [rlimits] configuration */
	fprintf(fp, "\n[rlimits]\n"
	            "rlimit-core=0\n"
	            "rlimit-data=4194304\n"
	            "rlimit-fsize=0\n"
	            "rlimit-nofile=256\n"
	            "rlimit-stack=4194304\n"
	            "rlimit-nproc=3\n");

	fclose(fp);
}

void start_mdns(void)
{
	int debug;

	if (nvram_get_int("g_upgrade") || nvram_get_int("g_reboot"))
		return;

	if (!nvram_get_int("mdns_enable"))
		return;

	if (serialize_restart("avahi-daemon", 1))
		return;

	mkdir_if_none(avahicfgpath);
	mkdir_if_none(avahisrvpath);

	debug = nvram_get_int("mdns_debug");

	/* alternative (user) configuration file */
	if (f_exists(avahicfgalt)) {
		if (debug)
			eval("avahi-daemon", "-D", "-f", (char *)avahicfgalt, "--debug");
		else
			eval("avahi-daemon", "-D", "-f", (char *)avahicfgalt);
	}
	else {
		generate_mdns_config();

		if (debug)
			eval("avahi-daemon", "-D", "--debug");
		else
			eval("avahi-daemon", "-D");
	}
}

void stop_mdns(void)
{
	if (serialize_restart("avahi-daemon", 0))
		return;

	killall_tk_period_wait("avahi-daemon", 50);
}
#endif /* TCONFIG_MDNS */

#ifdef TCONFIG_IRQBALANCE
void stop_irqbalance(void)
{
	if (serialize_restart("irqbalance", 0))
		return;

	if (pidof("irqbalance") > 0) {
		killall_tk_period_wait("irqbalance", 50);
		logmsg(LOG_INFO, "irqbalance is stopped");
	}
}

void start_irqbalance(void)
{
	int ret;

	if (serialize_restart("irqbalance", 1))
		return;

#ifndef TOMATO64
	ret = eval("irqbalance", "-t", "10", "-s", "/var/run/irqbalance.pid");
#else
	/* Platforms that pin their NIC IRQs ban them from irqbalance via the policy script */
	if (f_exists("/usr/libexec/platform/irq-affinity.sh"))
		ret = eval("irqbalance", "-t", "10", "-s", "/var/run/irqbalance.pid", "-l", "/usr/libexec/platform/irq-affinity.sh");
	else
		ret = eval("irqbalance", "-t", "10", "-s", "/var/run/irqbalance.pid");
#endif /* TOMATO64 */

	if (ret)
		logmsg(LOG_ERR, "starting irqbalance failed ...");
	else
		logmsg(LOG_INFO, "irqbalance is started");
}
#endif /* TCONFIG_IRQBALANCE */

#ifdef TCONFIG_FANCTRL
void start_phy_tempsense(void)
{
	/* renice to high priority (10) - avoid revs fluctuations on high CPU load */
	char *phy_tempsense_argv[] = { "nice", "-n", "-10", "phy_tempsense", NULL };

	stop_phy_tempsense();

	_eval(phy_tempsense_argv, NULL, 0, &pid_phy_tempsense);
}

void stop_phy_tempsense(void)
{
	pid_phy_tempsense = -1;
	killall_tk_period_wait("phy_tempsense", 50);
}
#endif /* TCONFIG_FANCTRL */

#ifdef TCONFIG_ADBLOCK
void start_adblock(int update)
{
	if (nvram_get_int("g_upgrade") || nvram_get_int("g_reboot"))
		return;

	if (!nvram_get_int("adblock_enable"))
		return;

	killall("adblock", SIGTERM);
	sleep(1);
	if (update)
		xstart(adblockexe, "update");
	else
		xstart(adblockexe, "delay");
}

void stop_adblock(void)
{
	xstart(adblockexe, "stop");
}
#endif /* TCONFIG_ADBLOCK */

#ifdef TOMATO64
void start_zram(void)
{
	if (nvram_get_int("g_upgrade") || nvram_get_int("g_reboot"))
		return;

	if (!nvram_get_int("zram_enable"))
		return;

	xstart("/sbin/zram", "start");
}

void stop_zram(void)
{
	xstart("/sbin/zram", "stop");
}

void start_cpufreq(void)
{
	char path[128];
	const char *governor;
	int i;

	if (nvram_get_int("g_upgrade") || nvram_get_int("g_reboot"))
		return;

	governor = nvram_safe_get("cpu_governor");
	if (*governor == '\0')
		return;	/* empty = use kernel default */

	/* apply to all CPUs */
	for (i = 0; i < 128; i++) {
		snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/cpufreq/scaling_governor", i);
		if (f_write_string(path, governor, 0, 0) <= 0)
			break;	/* no more CPUs with cpufreq */
	}

	logmsg(LOG_INFO, "cpufreq: set governor to '%s'", governor);
}

void stop_cpufreq(void)
{
	/* no-op: governor persists until changed */
}

#ifdef TOMATO64_HAS_FAN
void start_fan(void)
{
	if (nvram_get_int("g_upgrade") || nvram_get_int("g_reboot"))
		return;

	/* fanctl discovers the hardware itself and is a no-op on fanless devices */
	xstart("/usr/bin/fanctl", "apply");
}

void stop_fan(void)
{
	/* no-op: the kernel keeps managing the fan from the trip points */
}
#endif /* TOMATO64_HAS_FAN */
#endif /* TOMATO64 */

#ifdef TCONFIG_IPV6
static int write_ipv6_dns_servers(FILE *f, const char *prefix, char *dns, const char *suffix, int once)
{
	char p[INET6_ADDRSTRLEN + 1], *next = NULL;
	struct in6_addr addr;
	int cnt = 0;

	foreach(p, dns, next) {
		/* verify that this is a valid IPv6 address */
		if (inet_pton(AF_INET6, p, &addr) == 1) {
			fprintf(f, "%s%s%s", (once && cnt) ? "" : prefix, p, suffix);
			++cnt;
		}
	}

	return cnt;
}
#endif

void dns_to_resolv(void)
{
	FILE *f;
	const dns_list_t *dns;
	char *trig_ip;
	int i;
	mode_t m;
	char wan_prefix[] = "wanXX";
	int wan_unit, mwan_num;
	int append = 0;
	int exclusive = 0;
	char tmp[64];

	mwan_num = mwan_active_num();
	/* WAN0 stores static DNS settings even when WAN is disabled. */
	if (mwan_num == 0)
		mwan_num = 1;

	for (wan_unit = 1; wan_unit <= mwan_num; ++wan_unit) {
		get_wan_prefix(wan_unit, wan_prefix, sizeof(wan_prefix));

		/* skip inactive WAN connections */
		if ((check_wanup(wan_prefix) == 0) &&
		    get_wanx_proto(wan_prefix) != WP_DISABLED &&
		    get_wanx_proto(wan_prefix) != WP_PPTP &&
		    get_wanx_proto(wan_prefix) != WP_L2TP &&
		    !atoi(wan_nvram_get(wan_unit, "ppp_demand", tmp, sizeof(tmp))))
		{
			logmsg(LOG_DEBUG, "*** %s: %s (proto:%d) is not UP, not P-t-P or On Demand, SKIP ADD", __FUNCTION__, wan_prefix, get_wanx_proto(wan_prefix));
			continue;
		}
		else {
			logmsg(LOG_DEBUG, "*** %s: %s (proto:%d) is OK to ADD", __FUNCTION__, wan_prefix, get_wanx_proto(wan_prefix));
			append++;
		}
		m = umask(022); /* 077 from pppoecd */
		if ((f = fopen(dmresolv, (append == 1) ? "w" : "a")) != NULL) { /* write / append */
			if (append == 1)
				/* check for VPN DNS entries */
				exclusive = (write_pptpc_resolv(f)
#ifdef TCONFIG_OPENVPN
				             || write_ovpn_resolv(f)
#endif
				);

			logmsg(LOG_DEBUG, "*** %s: exclusive: %d", __FUNCTION__, exclusive);
			if (!exclusive) { /* exclusive check */
#ifdef TCONFIG_IPV6
				if ((write_ipv6_dns_servers(f, "nameserver ", nvram_safe_get("ipv6_dns"), "\n", 0) == 0) || (nvram_get_int("wan_addget"))) { /* addget only for the first WAN */
					if (append == 1) /* only once */
						write_ipv6_dns_servers(f, "nameserver ", nvram_safe_get("ipv6_get_dns"), "\n", 0);
				}
#endif
				dns = get_dns(wan_prefix); /* static buffer */
				if (dns->count == 0) {
					/* put a pseudo DNS IP to trigger Connect On Demand */
					if (prefix_nvram_match(wan_prefix, "ppp_demand", "1", tmp, sizeof(tmp))) {
						switch (get_wanx_proto(wan_prefix)) {
							case WP_PPPOE:
							case WP_PPP3G:
							case WP_PPTP:
							case WP_L2TP:
								/* The nameserver IP specified below used to be 1.1.1.1, however this became an legit IP address of a public recursive DNS server,
								 * defeating the purpose of specifying a bogus DNS server in order to trigger Connect On Demand.
								 * An IP address from TEST-NET-2 block was chosen here, as RFC 5737 explicitly states this address block
								 * should be non-routable over the public internet. In effect since January 2010.
								 * Further info: https://linksysinfo.org/index.php?threads/tomato-using-1-1-1-1-for-pppoe-connect-on-demand.74102/
								 * Also add possibility to change that IP (198.51.100.1) in GUI by the user
								 */
								trig_ip = prefix_nvram_get(wan_prefix, "ppp_demand_dnsip", tmp, sizeof(tmp));
								logmsg(LOG_DEBUG, "*** %s: no servers for %s: put a pseudo DNS (non-routable on public internet) IP %s to trigger Connect On Demand", __FUNCTION__, wan_prefix, trig_ip);
								fprintf(f, "nameserver %s\n", trig_ip);
								break;
						}
					}
				}
				else {
					fprintf(f, "# dns for %s:\n", wan_prefix);
					for (i = 0; i < dns->count; i++) {
						if (dns->dns[i].port == 53) { /* resolv.conf doesn't allow for an alternate port */
							fprintf(f, "nameserver %s\n", inet_ntoa(dns->dns[i].addr));
							logmsg(LOG_DEBUG, "*** %s: %s DNS %s to %s [%s]", ((append == 1) ? "write" : "append"), __FUNCTION__, inet_ntoa(dns->dns[i].addr), dmresolv, wan_prefix);
						}
					}
				}
			}
			fclose(f);
		}
		else {
			logerr(__FUNCTION__, __LINE__, dmresolv);
			umask(m);
			return;
		}
		umask(m);

	} /* end for (wan_unit = 1; wan_unit <= mwan_num; ++wan_unit) */
}

void start_httpd(void)
{
	int ret;

	if (serialize_restart("httpd", 1))
		return;

	if (nvram_match("web_css", "online"))
		xstart("/usr/sbin/ttb");

	/* set www dir */
	if (nvram_match("web_dir", "jffs"))
		chdir("/jffs/www");
	else if (nvram_match("web_dir", "opt"))
		chdir("/opt/www");
	else if (nvram_match("web_dir", "tmp"))
		chdir("/tmp/www");
	else
		chdir("/www");

	sleep(1);
	if (nvram_get_int("http_nocache"))
		ret = eval("httpd", "-N");
	else
		ret = eval("httpd");
	chdir("/");

	if (ret)
		logmsg(LOG_ERR, "starting httpd failed ...");
	else
		logmsg(LOG_INFO, "httpd is started");

#ifdef TOMATO64
		eval("/usr/bin/start_ttyd");
#endif /* TOMATO64 */
}

void stop_httpd(void)
{
	if (serialize_restart("httpd", 0))
		return;

	if (pidof("httpd") > 0) {
		killall_tk_period_wait("httpd", 50);
		logmsg(LOG_INFO, "httpd is stopped");
	}
#ifdef TOMATO64
	killall_tk_period_wait("ttyd", 50);
#endif /* TOMATO64 */
}

#ifdef TCONFIG_IPV6
static void add_ip6_lanaddr(void)
{
	char ip[INET6_ADDRSTRLEN + 4];
	const char *p;

	p = ipv6_router_address(NULL);
	if (*p) {
		snprintf(ip, sizeof(ip), "%s/%d", p, nvram_get_int("ipv6_prefix_length") ? : 64);

		eval("ip", "-6", "addr", "add", ip, "dev", nvram_safe_get("lan_ifname"));
	}
}

void start_ipv6_tunnel(void)
{
	char ip[INET6_ADDRSTRLEN + 4];
	char ip_tmp[INET6_ADDRSTRLEN + 4];
	struct in_addr addr4;
	struct in6_addr addr;
	char *wanip, *mtu, *tun_dev;
	int service;
	char wan_prefix[] = "wanXX";
	int wan_unit, mwan_num;

	mwan_num = mwan_active_num();

	for (wan_unit = 1; wan_unit <= mwan_num; ++wan_unit) {
		get_wan_prefix(wan_unit, wan_prefix, sizeof(wan_prefix));
		if (check_wanup(wan_prefix))
			break;
	}

	if (wan_unit > mwan_num) {
		logmsg(LOG_DEBUG, "*** %s: no active WAN interface found", __FUNCTION__);
		return;
	}

	service = get_ipv6_service();
	tun_dev = (char *)get_wan6face();
	wanip = (char *)get_wanip(wan_prefix);

	mtu = (nvram_get_int("ipv6_tun_mtu") > 0) ? nvram_safe_get("ipv6_tun_mtu") : "1480";

	modprobe("sit");

	eval("ip", "tunnel", "add", tun_dev, "mode", "sit", "remote", (service == IPV6_ANYCAST_6TO4) ? "any" : nvram_safe_get("ipv6_tun_v4end"), "local", wanip, "ttl", nvram_safe_get("ipv6_tun_ttl"));
	eval("ip", "link", "set", tun_dev, "mtu", mtu, "up");

	nvram_set("ipv6_ifname", tun_dev);

	if (service == IPV6_ANYCAST_6TO4) {
		int prefixlen = 16;
		int mask4size = 0;

		addr4.s_addr = 0;
		memset(&addr, 0, sizeof(addr));
		inet_aton(wanip, &addr4);
		addr.s6_addr16[0] = htons(0x2002);
		ipv6_mapaddr4(&addr, prefixlen, &addr4, mask4size);
		addr.s6_addr16[7] = htons(0x0001);
		inet_ntop(AF_INET6, &addr, ip_tmp, sizeof(ip_tmp));
		snprintf(ip, sizeof(ip), "%s/%d", ip_tmp, prefixlen);
		add_ip6_lanaddr();
	}
	/* static tunnel 6to4 */
	else
		snprintf(ip, sizeof(ip), "%s/%d", nvram_safe_get("ipv6_tun_addr"), nvram_get_int("ipv6_tun_addrlen") ? : 64);

	eval("ip", "-6", "addr", "add", ip, "dev", tun_dev);

	if (service == IPV6_ANYCAST_6TO4) {
		snprintf(ip, sizeof(ip), "::192.88.99.%d", nvram_get_int("ipv6_relay"));
		eval("ip", "-6", "route", "add", "2000::/3", "via", ip, "dev", tun_dev, "metric", "1");
	}
	else
		eval("ip", "-6", "route", "add", "::/0", "dev", tun_dev, "metric", "1");

	/* (re)start dnsmasq */
	if (service == IPV6_ANYCAST_6TO4) {
		stop_dnsmasq();
		start_dnsmasq();
	}
}

void stop_ipv6_tunnel(void)
{
	eval("ip", "tunnel", "del", (char *)get_wan6face());

	if (get_ipv6_service() == IPV6_ANYCAST_6TO4)
		/* get rid of old IPv6 address from lan iface */
		eval("ip", "-6", "addr", "flush", "dev", nvram_safe_get("lan_ifname"), "scope", "global");

	modprobe_r("sit");
}

void start_6rd_tunnel(void)
{
	const char *tun_dev, *wanip;
	int service, mask_len, prefix_len, local_prefix_len;
	char mtu[10], prefix[INET6_ADDRSTRLEN], relay[INET_ADDRSTRLEN];
	struct in_addr netmask_addr, relay_addr, relay_prefix_addr, wanip_addr;
	struct in6_addr prefix_addr, local_prefix_addr;
	char local_prefix[INET6_ADDRSTRLEN];
	char tmp_ipv6[INET6_ADDRSTRLEN + 4], tmp_ipv4[INET_ADDRSTRLEN + 4];
	char tmp[256], ping_file[64];
	FILE *f;
	char *ping_argv[6];
	char wan_prefix[] = "wanXX";
	char *wan_6rd;
	int wan_unit, mwan_num, ping_ok;

	mwan_num = mwan_active_num();

	for (wan_unit = 1; wan_unit <= mwan_num; ++wan_unit) {
		get_wan_prefix(wan_unit, wan_prefix, sizeof(wan_prefix));
		if (check_wanup(wan_prefix))
			break;
	}

	if (wan_unit > mwan_num) {
		logmsg(LOG_DEBUG, "*** %s: no active WAN interface found", __FUNCTION__);
		return;
	}

	service = get_ipv6_service();
	wanip = get_wanip(wan_prefix);
	tun_dev = get_wan6face();
	snprintf(mtu, sizeof(mtu), "%d", (nvram_get_int("wan_mtu") > 0) ? (nvram_get_int("wan_mtu") - 20) : 1280);

	/* maybe we can merge the ipv6_6rd_* variables into a single ipv_6rd_string (ala wan_6rd) to save nvram space? */
	if (service == IPV6_6RD) {
		logmsg(LOG_DEBUG, "*** %s: starting 6rd tunnel using manual settings", __FUNCTION__);
		mask_len = nvram_get_int("ipv6_6rd_ipv4masklen");
		prefix_len = nvram_get_int("ipv6_6rd_prefix_length");
		strlcpy(prefix, nvram_safe_get("ipv6_6rd_prefix"), sizeof(prefix));
		strlcpy(relay, nvram_safe_get("ipv6_6rd_borderrelay"), sizeof(relay));
	}
	else {
		logmsg(LOG_DEBUG, "*** %s: starting 6rd tunnel using automatic settings", __FUNCTION__);
		wan_6rd = nvram_safe_get("wan_6rd");
		if (sscanf(wan_6rd, "%d %d %45s %15s", &mask_len, &prefix_len, prefix, relay) < 4) {
			logmsg(LOG_DEBUG, "*** %s: wan_6rd string is missing or invalid (%s)", __FUNCTION__, wan_6rd);
			return;
		}
	}

	/* validate values that were passed */
	if ((mask_len < 0) || (mask_len > 32)) {
		logmsg(LOG_DEBUG, "*** %s: invalid mask_len value (%d)", __FUNCTION__, mask_len);
		return;
	}
	if ((prefix_len < 0) || (prefix_len > 128)) {
		logmsg(LOG_DEBUG, "*** %s: invalid prefix_len value (%d)", __FUNCTION__, prefix_len);
		return;
	}
	if (((32 - mask_len) + prefix_len) > 128) {
		logmsg(LOG_DEBUG, "*** %s: invalid combination of mask_len and prefix_len!", __FUNCTION__);
		return;
	}
	if (inet_pton(AF_INET6, prefix, &prefix_addr) != 1) {
		logmsg(LOG_DEBUG, "*** %s: invalid 6rd prefix (%s)", __FUNCTION__, prefix);
		return;
	}
	if (inet_pton(AF_INET, relay, &relay_addr) != 1) {
		logmsg(LOG_DEBUG, "*** %s: invalid 6rd relay (%s)", __FUNCTION__, relay);
		return;
	}

	snprintf(ping_file, sizeof(ping_file), "/tmp/6rd_ping.%ld", (long)getpid());

	ping_argv[0] = "ping";
	ping_argv[1] = "-q";
	ping_argv[2] = "-c";
	ping_argv[3] = "2";
	ping_argv[4] = relay;
	ping_argv[5] = NULL;

	_eval(ping_argv, ping_file, 0, NULL);

	if ((f = fopen(ping_file, "r")) == NULL) {
		logmsg(LOG_DEBUG, "*** %s: error obtaining ping data", __FUNCTION__);
		unlink(ping_file);
		return;
	}

	ping_ok = 0;
	while (fgets(tmp, sizeof(tmp), f) != NULL) {
		if (strstr(tmp, " 0% packet loss") != NULL) {
			ping_ok = 1;
			break;
		}
	}

	fclose(f);
	unlink(ping_file);

	if (!ping_ok) {
		logmsg(LOG_DEBUG, "*** %s: failed to ping border relay", __FUNCTION__);
		return;
	}

	/* get relay prefix from border relay address and mask */
	if (mask_len == 0)
		netmask_addr.s_addr = 0;
	else
		netmask_addr.s_addr = htonl(0xffffffff << (32 - mask_len));

	inet_aton(relay, &relay_addr);
	relay_prefix_addr.s_addr = relay_addr.s_addr & netmask_addr.s_addr;

	/* calculate the local prefix */
	inet_pton(AF_INET6, prefix, &prefix_addr);
	inet_pton(AF_INET, wanip, &wanip_addr);
	if (calc_6rd_local_prefix(&prefix_addr, prefix_len, mask_len, &wanip_addr, &local_prefix_addr, &local_prefix_len) == 0) {
		logmsg(LOG_DEBUG, "*** %s: error calculating local prefix", __FUNCTION__);
		return;
	}
	inet_ntop(AF_INET6, &local_prefix_addr, local_prefix, sizeof(local_prefix));

	snprintf(tmp_ipv6, sizeof(tmp_ipv6), "%s1", local_prefix);
	nvram_set("ipv6_rtr_addr", tmp_ipv6);
	nvram_set("ipv6_prefix", local_prefix);

	/* load sit module needed for the 6rd tunnel */
	modprobe("sit");

	/* create the 6rd tunnel */
	eval("ip", "tunnel", "add", (char *)tun_dev, "mode", "sit", "local", (char *)wanip, "ttl", nvram_safe_get("ipv6_tun_ttl"));

	snprintf(tmp_ipv6, sizeof(tmp_ipv6), "%s/%d", prefix, prefix_len);
	snprintf(tmp_ipv4, sizeof(tmp_ipv4), "%s/%d", inet_ntoa(relay_prefix_addr), mask_len);
	eval("ip", "tunnel", "6rd", "dev", (char *)tun_dev, "6rd-prefix", tmp_ipv6, "6rd-relay_prefix", tmp_ipv4);

	/* bring up the link */
	eval("ip", "link", "set", "dev", (char *)tun_dev, "mtu", (char *)mtu, "up");

	/* set the WAN address Note: IPv6 WAN CIDR should be: ((32 - ip6rd_ipv4masklen) + ip6rd_prefixlen) */
	snprintf(tmp_ipv6, sizeof(tmp_ipv6), "%s1/%d", local_prefix, local_prefix_len);
	eval("ip", "-6", "addr", "add", tmp_ipv6, "dev", (char *)tun_dev);

	/* set the LAN address Note: IPv6 LAN CIDR should be 64 */
	snprintf(tmp_ipv6, sizeof(tmp_ipv6), "%s1/%d", local_prefix, nvram_get_int("ipv6_prefix_length") ? : 64);
	eval("ip", "-6", "addr", "add", tmp_ipv6, "dev", nvram_safe_get("lan_ifname"));

	/* add default route via the border relay */
	snprintf(tmp_ipv6, sizeof(tmp_ipv6), "::%s", relay);
	eval("ip", "-6", "route", "add", "::/0", "via", tmp_ipv6, "dev", (char *)tun_dev);

	nvram_set("ipv6_ifname", (char *)tun_dev);

	/* (re)start dnsmasq */
	stop_dnsmasq();
	start_dnsmasq();
}

void stop_6rd_tunnel(void)
{
	eval("ip", "tunnel", "del", (char *)get_wan6face());
	eval("ip", "-6", "addr", "flush", "dev", nvram_safe_get("lan_ifname"), "scope", "global");

	modprobe_r("sit");
}

void start_ipv6(void)
{
	int service, i;
	char buffer[16];

	service = get_ipv6_service();

	/* check if turned on */
	if (service != IPV6_DISABLED) {

		ipv6_forward("default", 1); /* enable it for default */
		ipv6_forward("all", 1); /* enable it for all */
		ndp_proxy("default", 1);
		ndp_proxy("all", 1);

		/* check if "ipv6_accept_ra" (bit 1) for lan is enabled (via GUI, basic-ipv6.asp) and "ipv6_radvd" AND "ipv6_dhcpd" (SLAAC and/or DHCP with dnsmasq) is disabled (via GUI, advanced-dhcpdns.asp) */
		/* HINT: "ipv6_accept_ra" bit 0 ==> used for wan, "ipv6_accept_ra" bit 1 ==> used for lan interfaces (br0...br3) */
		/* check lanX / brX if available */
		for (i = 0; i < BRIDGE_COUNT; i++) {
			char *lan_ipaddr = bridge_nvram_get(i, "ipaddr", buffer, sizeof(buffer));

			if (*lan_ipaddr && strcmp(lan_ipaddr, "0.0.0.0") != 0) {
				char *lan_ifname = bridge_nvram_get(i, "ifname", buffer, sizeof(buffer));

				if (((nvram_get_int("ipv6_accept_ra") & 0x02) != 0) && !nvram_get_int("ipv6_radvd") && !nvram_get_int("ipv6_dhcpd"))
					/* accept_ra for brX */
					accept_ra(lan_ifname);
				else
					/* accept_ra default value for brX */
					accept_ra_reset(lan_ifname);
			}
		}
	}

	switch (service) {
		case IPV6_NATIVE:
		case IPV6_6IN4:
		case IPV6_MANUAL:
			add_ip6_lanaddr();
			break;
		case IPV6_NATIVE_DHCP:
		case IPV6_ANYCAST_6TO4:
			nvram_set("ipv6_rtr_addr", "");
			nvram_set("ipv6_prefix", "");
			break;
	}
}

void stop_ipv6(void)
{
	stop_ipv6_tunnel();
	stop_dhcp6c();

	ipv6_forward("default", 0); /* disable it for default */
	ipv6_forward("all", 0); /* disable it for all */
	ndp_proxy("default", 0);
	ndp_proxy("all", 0);

	eval("ip", "-6", "addr", "flush", "scope", "global");
	eval("ip", "-6", "route", "flush", "scope", "global");
}
#endif /* TCONFIG_IPV6 */

#ifdef TCONFIG_UPNP
void start_upnp(void)
{
	FILE *f;
	int enable, upnp_port, https;
	int ports[4];
	char uuid[45];
	char upnp_lanN[] = "upnp_lanXX";
	char lan_prefix[12], key[24];
	char tmp[8];
	char *lanip, *lanmask, *lanifname;
	char br;
	unsigned int i;
	unsigned int mwan_num = mwan_active_num();

	enable = nvram_get_int("upnp_enable");

	/* only if enabled and proto not disabled */
	if ((enable == 0) || (get_wan_proto() == WP_DISABLED))
		return;

	if (serialize_restart("miniupnpd", 1))
		return;

	add_upnp_defaults(); /* backup: check nvram! */

	mkdir(upnppath, 0777);

	/* alternative configuration file */
	if (f_exists(upnpcfgalt)) {
		xstart("miniupnpd", "-f", upnpcfgalt);
		return;
	}

	if ((f = fopen(upnpcfg, "w")) == NULL) {
		logerr(__FUNCTION__, __LINE__, upnpcfg);
		return;
	}

	/* GUI configuration */

	/* TODO: not implemented in GUI */
	upnp_port = nvram_get_int("upnp_port");
	if ((upnp_port < 0) || (upnp_port >= 0xFFFF))
		upnp_port = 0;

	for (i = 1; i <= mwan_num; i++) {
		get_wan_prefix(i, tmp, sizeof(tmp));
		if ((check_wanup(tmp)) || (i == 1))
			fprintf(f, "ext_ifname=%s\n", get_wanface(tmp));
	}
	fprintf(f, "port=%d\n"
	           "enable_upnp=%s\n"
	           "enable_pcp_pmp=%s\n"
	           "force_igd_desc_v1=yes\n"
	           "secure_mode=%s\n"
	           "pcp_allow_thirdparty=%s\n"
	           "upnp_forward_chain=upnp\n"
	           "upnp_nat_chain=upnp\n"
	           "upnp_nat_postrouting_chain=pupnp\n"
	           "notify_interval=%d\n"
	           "system_uptime=yes\n"
	           "ext_allow_private_ipv4=yes\n"
	           "friendly_name=Tomato64 UPnP IGD &amp; PCP\n"
	           "model_name=%s\n"
	           "model_url=https://tomato64.org/\n"
	           "manufacturer_name=Tomato64 Firmware\n"
	           "manufacturer_url=https://tomato64.org/\n"
	           /* Empty strings so that 1 and 00000000 are not reported */
	           "model_number=\n"
	           "serial=\n",
	           upnp_port,
	           (enable & 1) ? "yes" : "no",			/* upnp enable */
	           (enable & 2) ? "yes" : "no",			/* pcp_pmp enable */
	           nvram_get_int("upnp_secure") ? "yes" : "no",	/* secure_mode (only forward to self) */
	           nvram_get_int("upnp_secure") ? "no" : "yes",	/* allow third party */
	           nvram_get_int("upnp_ssdp_interval"),
	           nvram_safe_get("t_model_name"));

	https = nvram_get_int("https_enable");
	fprintf(f, "presentation_url=http%s://%s:%s/forward-upnp.asp\n", (https ? "s" : ""), nvram_safe_get("lan_ipaddr"), nvram_safe_get(https ? "https_lanport" : "http_lanport"));

	f_read_string("/proc/sys/kernel/random/uuid", uuid, sizeof(uuid));
	fprintf(f, "uuid=%s\n", uuid);

	/* move custom configuration before "allow" statements */
	/* discussion: http://www.linksysinfo.org/index.php?threads/miniupnpd-custom-config-syntax.70863/#post-256291 */
	fappend(f, upnpcfgcustom);
	fprintf(f, "%s\n", nvram_safe_get("upnp_custom"));

	for (br = 0; br < BRIDGE_COUNT; br++) {
		/* upnp_lan is bridge zero; higher bridges use upnp_lanN. */
		get_bridge_prefix(br, lan_prefix, sizeof(lan_prefix));
		snprintf(upnp_lanN, sizeof(upnp_lanN), "upnp_%s", lan_prefix);

		lanip = bridge_nvram_get(br, "ipaddr", key, sizeof(key));
		lanmask = bridge_nvram_get(br, "netmask", key, sizeof(key));
		lanifname = bridge_nvram_get(br, "ifname", key, sizeof(key));

		if (nvram_match(upnp_lanN, "1") && *lanifname) {
			fprintf(f, "listening_ip=%s\n", lanifname);

			/* not implemented in GUI */
			if ((ports[0] = nvram_get_int("upnp_min_port_ext")) > 0 &&
			    (ports[1] = nvram_get_int("upnp_max_port_ext")) > 0 &&
			    (ports[2] = nvram_get_int("upnp_min_port_int")) > 0 &&
			    (ports[3] = nvram_get_int("upnp_max_port_int")) > 0)
				fprintf(f, "allow %d-%d %s/%s %d-%d\n", ports[0], ports[1], lanip, lanmask, ports[2], ports[3]);
			else
				/* by default allow only redirection of ports above 1024 */
				fprintf(f, "allow 1024-65535 %s/%s 1024-65535\n", lanip, lanmask);
		}
	}
	fprintf(f, "deny 0-65535 0.0.0.0/0 0-65535\n");

	fclose(f);

	xstart("miniupnpd", "-f", (char *)upnpcfg);
}

void stop_upnp(void)
{
	if (serialize_restart("miniupnpd", 0))
		return;

	killall_tk_period_wait("miniupnpd", 50);

	/* clean-up */
	eval("rm", "-f", (char *)upnpcfg);
}
#endif /* TCONFIG_UPNP */

void start_cron(void)
{
	stop_cron();

	if (nvram_contains_word("log_events", "crond"))
		eval("crond");
	else
		eval("crond", "-l", "9");

	if (!nvram_contains_word("debug_norestart", "crond"))
		pid_crond = -2;
}

void stop_cron(void)
{
	pid_crond = -1;
	killall_tk_period_wait("crond", 50);
}

void start_hotplug2(void)
{
	stop_hotplug2();

	f_write_string("/proc/sys/kernel/hotplug", "", FW_NEWLINE, 0);
	xstart("hotplug2", "--persistent", "--no-coldplug");

	/* FIXME: Don't remember exactly why I put "sleep" here - but it was not for a race with check_services()... */
	sleep(1);

	if (!nvram_contains_word("debug_norestart", "hotplug2"))
		pid_hotplug2 = -2;
}

void stop_hotplug2(void)
{
	pid_hotplug2 = -1;
	killall_tk_period_wait("hotplug2", 50);
}

#ifdef TCONFIG_ZEBRA
void start_zebra(void)
{
	FILE *fp;
	int i, enabled;
	char lan_tx[32];
	char lan_rx[32];
	char lan_ifname[32];
	char lan_prefix[12];
	const char *tx;
	const char *rx;
	const char *ifname;
	char *wan_tx = nvram_safe_get("dr_wan_tx");
	char *wan_rx = nvram_safe_get("dr_wan_rx");
	char *wan_ifname = nvram_safe_get("wan_ifname");

	if (serialize_restart("zebra", 1))
		return;

	enabled = ((*wan_tx != '0') || (*wan_rx != '0'));

	if (!enabled) {
		for (i = 0; i < BRIDGE_COUNT; ++i) {
			/* Feature keys use "lan" for br0 and "lanN" for higher bridges. */
			get_bridge_prefix(i, lan_prefix, sizeof(lan_prefix));
			snprintf(lan_tx, sizeof(lan_tx), "dr_%s_tx", lan_prefix);
			snprintf(lan_rx, sizeof(lan_rx), "dr_%s_rx", lan_prefix);

			if ((*nvram_safe_get(lan_tx) != '0') || (*nvram_safe_get(lan_rx) != '0')) {
				enabled = 1;
				break;
			}
		}
	}

	if (!enabled)
		return;

	f_write(zebracfg, NULL, 0, 0, 0); /* blank */

	if ((fp = fopen(ripdcfg, "w")) == NULL) {
		logerr(__FUNCTION__, __LINE__, ripdcfg);
		return;
	}

	fprintf(fp, "router rip\n");

	for (i = 0; i < BRIDGE_COUNT; ++i) {
		ifname = bridge_nvram_get(i, "ifname", lan_ifname, sizeof(lan_ifname));

		if (*ifname)
			fprintf(fp, "network %s\n", ifname);
	}

	fprintf(fp, "network %s\n", wan_ifname);
	fprintf(fp, "redistribute connected\n");

	for (i = 0; i < BRIDGE_COUNT; ++i) {
		get_bridge_prefix(i, lan_prefix, sizeof(lan_prefix));
		snprintf(lan_tx, sizeof(lan_tx), "dr_%s_tx", lan_prefix);
		snprintf(lan_rx, sizeof(lan_rx), "dr_%s_rx", lan_prefix);

		tx = nvram_safe_get(lan_tx);
		rx = nvram_safe_get(lan_rx);
		ifname = bridge_nvram_get(i, "ifname", lan_ifname, sizeof(lan_ifname));

		if (*ifname) {
			fprintf(fp, "interface %s\n", ifname);
			if (*tx != '0')
				fprintf(fp, "ip rip send version %s\n", tx);
			if (*rx != '0')
				fprintf(fp, "ip rip receive version %s\n", rx);
		}
	}

	fprintf(fp, "interface %s\n", wan_ifname);

	if (*wan_tx != '0')
		fprintf(fp, "ip rip send version %s\n", wan_tx);
	if (*wan_rx != '0')
		fprintf(fp, "ip rip receive version %s\n", wan_rx);

	fprintf(fp, "router rip\n");

	for (i = 0; i < BRIDGE_COUNT; ++i) {
		get_bridge_prefix(i, lan_prefix, sizeof(lan_prefix));
		snprintf(lan_tx, sizeof(lan_tx), "dr_%s_tx", lan_prefix);
		snprintf(lan_rx, sizeof(lan_rx), "dr_%s_rx", lan_prefix);

		tx = nvram_safe_get(lan_tx);
		rx = nvram_safe_get(lan_rx);
		ifname = bridge_nvram_get(i, "ifname", lan_ifname, sizeof(lan_ifname));

		if (*ifname) {
			if (*tx == '0')
				fprintf(fp, "distribute-list private out %s\n", ifname);
			if (*rx == '0')
				fprintf(fp, "distribute-list private in %s\n", ifname);
		}
	}

	if (*wan_tx == '0')
		fprintf(fp, "distribute-list private out %s\n", wan_ifname);
	if (*wan_rx == '0')
		fprintf(fp, "distribute-list private in %s\n", wan_ifname);

	fprintf(fp, "access-list private deny any\n");

	//fprintf(fp, "debug rip events\n");
	//fprintf(fp, "log file /etc/ripd.log\n");
	fclose(fp);

	xstart("zebra", "-d");
	xstart("ripd",  "-d");
}

void stop_zebra(void)
{
	if (serialize_restart("zebra", 0))
		return;

	killall("zebra", SIGTERM);
	killall("ripd", SIGTERM);

	unlink(zebracfg);
	unlink(ripdcfg);
}
#endif /* #ifdef TCONFIG_ZEBRA */

void start_syslog(void)
{
	struct stat sb;
	char *argv[20];
	int argc;
	char *nv;
	char *b_opt = "";
	char rem[256];
	int n;
	char s[64];
	char cfg[256];
	char *rot_siz = "50";
	char *rot_keep = "1";
	char *log_file_path;
	char log_default[] = "/var/log/messages";
	char *log_min_level;

	argv[0] = "syslogd";
	argc = 1;

	if (nvram_get_int("log_dropdups"))
		argv[argc++] = "-D";

	if (nvram_get_int("log_remote")) {
		nv = nvram_safe_get("log_remoteip");
		if (*nv) {
			snprintf(rem, sizeof(rem), "%s:%s", nv, nvram_safe_get("log_remoteport"));
			argv[argc++] = "-R";
			argv[argc++] = rem;
		}
	}

	if (nvram_get_int("log_file")) {
		argv[argc++] = "-L";

		if (strcmp(nvram_safe_get("log_file_size"), "") != 0)
			rot_siz = nvram_safe_get("log_file_size");

		if (nvram_get_int("log_file_size") > 0)
			rot_keep = nvram_safe_get("log_file_keep");

		/* log to custom path */
		if (nvram_get_int("log_file_custom")) {
			log_file_path = nvram_safe_get("log_file_path");
			argv[argc++] = "-s";
			argv[argc++] = rot_siz;
			argv[argc++] = "-O";
			argv[argc++] = log_file_path;
			if (strcmp(nvram_safe_get("log_file_path"), log_default) != 0) {
				remove(log_default);
				symlink(log_file_path, log_default);
			}
		}
		else {
			/* Read options:    rotate_size(kb)    num_backups    logfilename.
			 * Ignore these settings and use defaults if the logfile cannot be written to.
			 */
			if (f_read_string("/etc/syslogd.cfg", cfg, sizeof(cfg)) > 0) {
				if ((nv = strchr(cfg, '\n')))
					*nv = 0;

				if ((nv = strtok(cfg, " \t"))) {
					if (isdigit(*nv))
						rot_siz = nv;
				}

				if ((nv = strtok(NULL, " \t")))
					b_opt = nv;

				if ((nv = strtok(NULL, " \t")) && *nv == '/') {
					if (f_write(nv, cfg, 0, FW_APPEND, 0) >= 0) {
						argv[argc++] = "-O";
						argv[argc++] = nv;
					}
					else {
						rot_siz = "50";
						b_opt = "";
					}
				}
			}
		}

		if (!(nvram_get_int("log_file_custom"))) {
			argv[argc++] = "-s";
			argv[argc++] = rot_siz;

			if (lstat(log_default, &sb) != -1)
				if (S_ISLNK(sb.st_mode))
					remove(log_default);
		}

		if (isdigit(*b_opt)) {
			argv[argc++] = "-b";
			argv[argc++] = b_opt;
		}
		else if (nvram_get_int("log_file_size") > 0) {
			argv[argc++] = "-b";
			argv[argc++] = rot_keep;
		}

		log_min_level = nvram_safe_get("log_min_level");
		argv[argc++] = "-l";
		argv[argc++] = log_min_level;
	}

	if (argc > 1) {
		argv[argc] = NULL;
		_eval(argv, NULL, 0, NULL);

		argv[0] = "klogd";
		argv[1] = NULL;
		_eval(argv, NULL, 0, NULL);

		/* used to be available in syslogd -m */
		n = nvram_get_int("log_mark");
		if (n > 0) {
			/* n is in minutes */
			if (n < 60)
				snprintf(rem, sizeof(rem), "*/%d * * * *", n);
			else if (n < 60 * 24)
				snprintf(rem, sizeof(rem), "0 */%d * * *", n / 60);
			else
				snprintf(rem, sizeof(rem), "0 0 */%d * *", n / (60 * 24));

			snprintf(s, sizeof(s), "%s logger -p syslog.info -- -- MARK --", rem);
			eval("cru", "a", "syslogdmark", s);
		}
		else {
			eval("cru", "d", "syslogdmark");
		}
	}
}

void stop_syslog(void)
{
	killall("klogd", SIGTERM);
	killall("syslogd", SIGTERM);
}

void start_igmp_proxy(void)
{
	FILE *fp;
	const char *nv;
	char igmp_buffer[32];
	char wan_prefix[] = "wanXX";
	int wan_unit, mwan_num, count = 0;
	int ret = 1;
	int i, enabled_interface;
	char lan_prefix[12];
	char key[32];
	char br;

	mwan_num = mwan_active_num();

	/* only if enabled */
	if (!nvram_get_int("multicast_pass"))
		return;

	/* custom configuration file */
	if (f_exists("/etc/igmp.alt"))
		ret = eval("igmpproxy", "/etc/igmp.alt");
	/* GUI configuration */
	else if ((fp = fopen(igmpcfg, "w")) != NULL) {
		fprintf(fp, "user nobody\n"); /* drop privileges */

		/* check that no LAN bridge is selected and use custom config */
		/* The configuration file must define one (or more) upstream interface(s) and one or more downstream interfaces,
		 * see https://github.com/pali/igmpproxy/commit/b55e0125c79fc9dbc95c6d6ab1121570f0c6f80f and
		 * see https://github.com/pali/igmpproxy/blob/master/igmpproxy.conf
		 */
		enabled_interface=0;
		for (i = 0; i < BRIDGE_COUNT; i++) {
			/* Preserve the legacy multicast_lan / multicast_lanN NVRAM names. */
			get_bridge_prefix(i, lan_prefix, sizeof(lan_prefix));
			snprintf(igmp_buffer, sizeof(igmp_buffer), "multicast_%s", lan_prefix);
			enabled_interface += nvram_get_int(igmp_buffer);
		}
		if (!enabled_interface) {
			fprintf(fp, "%s\n", nvram_safe_get("multicast_custom"));
			fclose(fp);
			ret = eval("igmpproxy", (char *)igmpcfg);
		}
		/* create default config for upstream/downstream interface(s) */
		else {
			if (nvram_get_int("multicast_quickleave"))
				fprintf(fp, "quickleave\n");

			for (wan_unit = 1; wan_unit <= mwan_num; ++wan_unit) {
				get_wan_prefix(wan_unit, wan_prefix, sizeof(wan_prefix));
				if ((check_wanup(wan_prefix)) && (get_wanx_proto(wan_prefix) != WP_DISABLED)) {
					count++;
					/*
					 * Configuration for Upstream Interface
					 * Example:
					 * phyint ppp0 upstream ratelimit 0 threshold 1
					 * altnet 193.158.35.0/24
					 */
					fprintf(fp, "phyint %s upstream ratelimit 0 threshold 1\n", get_wanface(wan_prefix));
					/* check for allowed remote network address, see note at GUI advanced-firewall.asp */
					if ((nvram_get("multicast_altnet_1") != NULL) || (nvram_get("multicast_altnet_2") != NULL) || (nvram_get("multicast_altnet_3") != NULL)) {
						if (((nv = nvram_get("multicast_altnet_1")) != NULL) && (*nv)) {
							snprintf(igmp_buffer, sizeof(igmp_buffer),"%s", nv); /* copy to buffer */
							fprintf(fp, "\taltnet %s\n", igmp_buffer); /* with the following format: a.b.c.d/n - Example: altnet 10.0.0.0/16 */
							logmsg(LOG_INFO, "igmpproxy: multicast_altnet_1 = %s", igmp_buffer);
						}

						if (((nv = nvram_get("multicast_altnet_2")) != NULL) && (*nv)) {
							snprintf(igmp_buffer, sizeof(igmp_buffer),"%s", nv); /* copy to buffer */
							fprintf(fp, "\taltnet %s\n", igmp_buffer); /* with the following format: a.b.c.d/n - Example: altnet 10.0.0.0/16 */
							logmsg(LOG_INFO, "igmpproxy: multicast_altnet_2 = %s", igmp_buffer);
						}

						if (((nv = nvram_get("multicast_altnet_3")) != NULL) && (*nv)) {
							snprintf(igmp_buffer, sizeof(igmp_buffer),"%s", nv); /* copy to buffer */
							fprintf(fp, "\taltnet %s\n", igmp_buffer); /* with the following format: a.b.c.d/n - Example: altnet 10.0.0.0/16 */
							logmsg(LOG_INFO, "igmpproxy: multicast_altnet_3 = %s", igmp_buffer);
						}
					}
					else
						fprintf(fp, "\taltnet 0.0.0.0/0\n"); /* default, allow all! */
				}
			}
			if (!count) {
				fclose(fp);
				unlink(igmpcfg);
				return;
			}

			for (br = 0; br < BRIDGE_COUNT; br++) {
				char *lan_ifname;

				get_bridge_prefix(br, lan_prefix, sizeof(lan_prefix));
				snprintf(key, sizeof(key), "multicast_%s", lan_prefix);
				lan_ifname = bridge_nvram_get(br, "ifname", igmp_buffer, sizeof(igmp_buffer));

				if (nvram_match(key, "1") && *lan_ifname) {
				/*
				 * Configuration for Downstream Interface
				 * Example:
				 * phyint br0 downstream ratelimit 0 threshold 1
				 */
					fprintf(fp, "phyint %s downstream ratelimit 0 threshold 1\n", lan_ifname);
				}
			}
			fclose(fp);
			ret = eval("igmpproxy", (char *)igmpcfg);
		}
	}
	else {
		logerr(__FUNCTION__, __LINE__, igmpcfg);
		return;
	}

	if (!nvram_contains_word("debug_norestart", "igmprt"))
		pid_igmp = -2;

	if (ret)
		logmsg(LOG_ERR, "starting igmpproxy failed ...");
	else
		logmsg(LOG_INFO, "igmpproxy is started");

}

void stop_igmp_proxy(void)
{
	pid_igmp = -1;
	if (pidof("igmpproxy") > 0) {
		killall_tk_period_wait("igmpproxy", 50);
		logmsg(LOG_INFO, "igmpproxy is stopped");
	}

	/* clean-up */
	unlink(igmpcfg);
}

void start_udpxy(void)
{
	char wan_prefix[] = "wan"; /* not yet mwan ready, use wan for now */
	char buffer[32], buffer2[16], lan_ifname[32], lan_prefix[12];
	char *argv[12];
	int i, argc, bind_lan;

	/* only if enabled */
	if (!nvram_get_int("udpxy_enable"))
		return;

	if ((check_wanup(wan_prefix)) && (get_wanx_proto(wan_prefix) != WP_DISABLED)) {
		if (strlen(nvram_safe_get("udpxy_wanface")) > 0)
			snprintf(buffer, sizeof(buffer), "%s", nvram_safe_get("udpxy_wanface")); /* user entered upstream interface */
		else
			snprintf(buffer, sizeof(buffer), "%s", get_wanface(wan_prefix)); /* copy wanface to buffer */

		bind_lan = 0;
		lan_ifname[0] = '\0';

		/* Check configured bridges and bind udpxy to the first selected one. */
		for (i = 0; i < BRIDGE_COUNT; i++) {
			/* Preserve the legacy udpxy_lan / udpxy_lanN NVRAM names. */
			get_bridge_prefix(i, lan_prefix, sizeof(lan_prefix));
			snprintf(buffer2, sizeof(buffer2), "udpxy_%s", lan_prefix);

			if (nvram_match(buffer2, "1") && *bridge_nvram_get(i, "ipaddr", buffer2, sizeof(buffer2))) {
				strlcpy(lan_ifname, bridge_nvram_get(i, "ifname", buffer2, sizeof(buffer2)), sizeof(lan_ifname));
				bind_lan = 1;
				break; /* start udpxy only once and only for one lanX */
			}
		}

		argc = 0;
		argv[argc++] = "udpxy";

		if (nvram_get_int("udpxy_stats"))
			argv[argc++] = "-S";

		argv[argc++] = "-p";
		argv[argc++] = nvram_safe_get("udpxy_port");
		argv[argc++] = "-c";
		argv[argc++] = nvram_safe_get("udpxy_clients");

		if (bind_lan) {
			argv[argc++] = "-a";
			argv[argc++] = lan_ifname;
		}

		argv[argc++] = "-m";
		argv[argc++] = buffer;
		argv[argc] = NULL;

		_eval(argv, NULL, 0, NULL);
	}
}

void stop_udpxy(void)
{
	killall_tk_period_wait("udpxy", 50);
}

void set_tz(void)
{
	f_write_string("/etc/TZ", nvram_safe_get("tm_tz"), (FW_CREATE | FW_NEWLINE), 0644);
#ifdef TOMATO64
	tzset();
	quota_set_kernel_tz();
#endif /* TOMATO64 */
}

void start_ntpd(void)
{
	FILE *f;
	char *servers, *ptr;
	const char *ntp_server;
	int servers_len = 0, ntp_updates_int = 0, index = 1, ret;
	char *ntpd_argv[] = { "/usr/sbin/ntpd", NULL, NULL, NULL, NULL, NULL, NULL }; /* -ddddddd -q -S /sbin/ntpd_synced -l */

	if (serialize_restart("ntpd", 1))
		return;

	set_tz();

#ifndef TOMATO64
	if ((nvram_get_int("dnscrypt_proxy")) || (nvram_get_int("stubby_proxy")))
		eval("ntp2ip");
#else
	/* an encrypted DNS backend may not resolve until the clock is set */
	if (dns_backend_active() != DNS_BACKEND_NONE)
		eval("ntp2ip");
#endif /* TOMATO64 */

	/* this is the nvram var defining how the server should be run / how often to sync */
	ntp_updates_int = nvram_get_int("ntp_updates");

	/* the FreshTomato GUI allows the user to select an NTP Server region, and then string concats 1. 2. and 3. as prefix
	 * therefore, the nvram variable contains a string of 3 NTP servers - This code separates them and passes them to
	 * ntpd as separate parameters. this code should continue to work if GUI is changed to only store 1 value in the NVRAM var
	 */
	if (ntp_updates_int >= 0) { /* -1 = never */
		ntp_server = nvram_safe_get("ntp_server");
		if (strpbrk(ntp_server, "\r\n")) {
			logmsg(LOG_ERR, "ntpd: invalid line break in ntp_server, exiting");
			return;
		}
		servers_len = strlen(ntp_server);

		/* allocating memory dynamically both so we don't waste memory, and in case of unanticipatedly long server name in nvram */
		if ((servers = malloc(servers_len + 1)) == NULL) {
			logmsg(LOG_ERR, "ntpd: failed allocating memory, exiting");
			return; /* just get out if we couldn't allocate memory */
		}

		/* get the space separated list of ntp servers */
		strlcpy(servers, ntp_server, servers_len + 1);

		/* put the servers into the ntp config file */
		if ((f = fopen("/etc/ntp.conf", "w")) != NULL) {
			ptr = strtok(servers, " ");
			while(ptr) {
				fprintf(f, "server %s\n", ptr);
				ptr = strtok(NULL, " ");
			}
			fclose(f);
		}
		else {
			logerr(__FUNCTION__, __LINE__, "/etc/ntp.conf");
			free(servers);
			return;
		}

		free(servers);

		if (nvram_contains_word("log_events", "ntp")) /* add verbose (doesn't work right now) */
			ntpd_argv[index++] = "-ddddddd";

		/* Register the synchronization hook before the first update.
		 * In one-shot mode BusyBox must run it before exiting.
		 */
		ntpd_argv[index++] = "-S";
		ntpd_argv[index++] = "/sbin/ntpd_synced";

		if (ntp_updates_int == 0) /* only at startup, then quit */
			ntpd_argv[index++] = "-q";
		else if (ntp_updates_int >= 1) { /* auto adjusted timing by ntpd since it doesn't currently implement minpoll and maxpoll */
			if (nvram_get_int("ntpd_enable")) /* enable local NTP server */
				ntpd_argv[index++] = "-l";

			/* add daily restart to cron */
			eval("cru", "a", "ntpd_restart", "11 4 * * * /sbin/ntpd_restart");
		}

		ret = _eval(ntpd_argv, NULL, 0, NULL);

		if (!nvram_contains_word("debug_norestart", "ntpd"))
			pid_ntpd = -2;

		if (ret)
			logmsg(LOG_ERR, "starting ntpd failed ...");
		else
			logmsg(LOG_INFO, "ntpd is started");
	}
}

void stop_ntpd(void)
{
	if (serialize_restart("ntpd", 0))
		return;

	/* always try to remove from cron */
	eval("cru", "d", "ntpd_restart");

	pid_ntpd = -1;
	if (pidof("ntpd") > 0) {
		killall_tk_period_wait("ntpd", 50);
		logmsg(LOG_INFO, "ntpd is stopped");
	}
}

int ntpd_synced_main(int argc, char *argv[])
{
	char message[300];
	char *stratum = safe_getenv("stratum");
	char *offset = safe_getenv("offset");
	char *freq_drift_ppm = safe_getenv("freq_drift_ppm");
	char *poll_interval = safe_getenv("poll_interval");
	char *server_hostname = safe_getenv("server_hostname");
	char *server_ip = safe_getenv("server_ip");
	char *discipline_jitter = safe_getenv("discipline_jitter");
	char *end;
	unsigned long stratum_num;
	int initial_sync = 0;
	int became_ready = 0;
	int lock;
	int fd;

	if (argc == 2) {
		if (!strcmp(argv[1], "step")) {
			initial_sync = 1;
		}
		else if (!strcmp(argv[1], "stratum")) {
			stratum_num = strtoul(stratum, &end, 10);
			if (*stratum != '\0' && *end == '\0'
			 && stratum_num > 0 && stratum_num < 16
			) {
				initial_sync = 1;
			}
		}
	}

	/* A step may be followed almost immediately by a stratum hook.
	 * Serialize the transition so dependent services are restarted once.
	 */
	if (initial_sync) {
		lock = file_lock("ntpd_synced");
		if (!nvram_match("ntp_ready", "1")) {
			nvram_set("ntp_ready", "1");
			became_ready = 1;
		}
		file_unlock(lock);
	}

	if (became_ready) {
		logmsg(LOG_INFO, "initial clock synchronized");

		/* serialize against dhcp6c_state_main(), which restarts the same services */
		fd = file_lock("ntpd_dhcp6c_restart");

		stop_httpd();
		start_httpd();
		start_sched();
		stop_ddns();
		start_ddns();
#ifdef TCONFIG_DNSCRYPT
		stop_dnscrypt();
		start_dnscrypt();
#endif
#ifdef TCONFIG_STUBBY
		stop_stubby();
		start_stubby();
#endif
#ifdef TCONFIG_CTRLD
		stop_ctrld();
		start_ctrld();
#endif
#ifdef TCONFIG_DNSSEC
		if (nvram_get_int("dnssec_enable"))
			reload_dnsmasq();
#endif
#ifdef TCONFIG_OPENVPN
		start_ovpn_eas();
#endif
#ifdef TCONFIG_WIREGUARD
		start_wg_eas();
#endif
#ifdef TCONFIG_MDNS
		stop_mdns();
		start_mdns();
#endif
#ifdef TOMATO64
		/* We can track quotas now that the time has been set */
		if (nvram_get_int("quota_enable")) {
			quota_set_kernel_tz();
			restart_firewall();
		}
#endif /* TOMATO64 */

		file_unlock(fd);
	}

	snprintf(message, sizeof(message), "Server: %s (%s)\n"
					   "Poll Interval: %ss\n"
					   "Stratum: %s\n"
					   "Offset: %ss\n"
					   "Jitter: %ss\n"
					   "Frequency: %sppm\n",
					    server_ip, server_hostname,
					    poll_interval,
					    stratum,
					    offset,
					    discipline_jitter,
					    freq_drift_ppm);

	if (f_write_string("/tmp/ntpd", message, 0, 0644) < 0)
		return 1;

	return 0;
}

int ntpd_restart_main(int argc, char *argv[])
{
	logmsg(LOG_INFO, "ntpd: daily service restart");
	stop_ntpd();
	start_ntpd();
	return 0;
}

/*
 * Stop a statistics daemon while allowing its backup helper to finish.
 * @param daemon  daemon process name used by pidof() and the final log message
 * @param caller  wrapper function name preserved in the debug log
 * @return        none
 */
static void stop_stats(const char *daemon, const char *caller)
{
	int n, m;
	pid_t pid, pidz, ppidz;
	int w = 0;

	n = 60;
	m = 15;
	while ((n-- > 0) && ((pid = pidof((char *)daemon)) > 0)) {
		w = 1;
		pidz = pidof("gzip");
		if (pidz < 0)
			pidz = pidof("cp");

		ppidz = -1;
		if (pidz > 0)
			ppidz = ppid(ppid(pidz));

		if ((m > 0) && (pidz > 0) && (pid == ppidz)) {
			logmsg(LOG_DEBUG, "*** %s: (PID %d) shutting down, waiting for helper process to complete (PID %d, PPID %d)", caller, pid, pidz, ppidz);
			--m;
		}
		else
			kill(pid, SIGTERM);

		sleep(1);
	}
	if ((w == 1) && (n > 0))
		logmsg(LOG_INFO, "%s stopped", daemon);
}

static void stop_rstats(void)
{
	stop_stats("rstats", __FUNCTION__);
}

static void start_rstats(int new)
{
	if (nvram_get_int("rstats_enable")) {
		add_rstats_defaults(); /* backup: check nvram! */
		stop_rstats();
		if (new)
			xstart("rstats", "--new");
		else
			xstart("rstats");

		logmsg(LOG_INFO, "starting rstats%s", (new ? " (new datafile)" : ""));
	}
}

static void stop_cstats(void)
{
	stop_stats("cstats", __FUNCTION__);
}

static void start_cstats(int new)
{
	if (nvram_get_int("cstats_enable")) {
		add_cstats_defaults(); /* backup: check nvram! */
		stop_cstats();
		if (new)
			xstart("cstats", "--new");
		else
			xstart("cstats");

		logmsg(LOG_INFO, "starting cstats%s", (new ? " (new datafile)" : ""));
	}
}

#ifdef TCONFIG_MEDIA_SERVER
static void start_media_server(int force)
{
	FILE *f;
	int port, https;
	pid_t pid;
	char *dbdir;
	char *argv[10];
	char *conf_file;
	static int once = 1;
	int ret, index, i;
	char *msi;
	unsigned char ea[ETHER_ADDR_LEN];
	char serial[18], uuident[37];
	char buffer[32], buffer2[8], buffer3[32];
	char *buf, *p, *q;
	char *path, *restricted;

	/* only if enabled or forced */
	if (!nvram_get_int("ms_enable") && force == 0)
		return;

	if (serialize_restart("minidlna", 1))
		return;

	conf_file = f_exists("/etc/minidlna.alt") ? "/etc/minidlna.alt" : "/etc/minidlna.conf";

	if (!f_exists("/etc/minidlna.alt")) {
		if ((f = fopen(conf_file, "w")) != NULL) {
			port = nvram_get_int("ms_port");
			https = nvram_get_int("https_enable");
			msi = nvram_safe_get("ms_ifname");
			dbdir = nvram_safe_get("ms_dbdir");
			if (!(*dbdir))
				dbdir = NULL;

			mkdir_if_none(dbdir ? : "/var/lib/minidlna");

			/* persistent ident (router's mac as serial) */
			if (!ether_atoe(nvram_safe_get("lan_hwaddr"), ea) && !gen_urandom(NULL, ea, ETHER_ADDR_LEN, 0))
				memset(ea, 0, sizeof(ea));

			snprintf(serial, sizeof(serial), "%02x:%02x:%02x:%02x:%02x:%02x", ea[0], ea[1], ea[2], ea[3], ea[4], ea[5]);
			snprintf(uuident, sizeof(uuident), "4d696e69-444c-164e-9d41-%02x%02x%02x%02x%02x%02x", ea[0], ea[1], ea[2], ea[3], ea[4], ea[5]);

			if (strlen(msi)) {
				buffer3[0] = '\0';

				for (i = 0; i < BRIDGE_COUNT; i++) {
					char *lan_ifname = bridge_nvram_get(i, "ifname", buffer, sizeof(buffer));

					snprintf(buffer2, sizeof(buffer2), "br%d", i);
					if (*lan_ifname && (strstr(msi, buffer2) != NULL)) { /* bridge is up & present in 'ms_ifname' */
						if (strlen(buffer3) > 0)
							strlcat(buffer3, ",", sizeof(buffer3));

						strlcat(buffer3, buffer2, sizeof(buffer3));
					}
				}
				msi = buffer3;
			}

			fprintf(f, "network_interface=%s\n"
			           "port=%d\n"
			           "friendly_name=Tomato64 DLNA Server\n"
			           "db_dir=%s/.db\n"
			           "enable_tivo=%s\n"
			           "strict_dlna=%s\n"
			           "presentation_url=http%s://%s:%s/nas-media.asp\n"
			           "inotify=%s\n"
			           "notify_interval=600\n"
			           "album_art_names=Cover.jpg/cover.jpg/AlbumArtSmall.jpg/albumartsmall.jpg/AlbumArt.jpg/albumart.jpg/Album.jpg/album.jpg/Folder.jpg/folder.jpg/Thumb.jpg/thumb.jpg\n"
			           "log_dir=/var/log\n"
			           "log_level=general,artwork,database,inotify,scanner,metadata,http,ssdp,tivo=warn\n"
			           "serial=%s\n"
			           "uuid=%s\n"
			           "model_name=Windows Media Connect compatible (MiniDLNA)\n"
			           "model_number=%s\n\n"
			           "# Custom config\n"
			           "%s\n",
			           strlen(msi) ? msi : nvram_safe_get("lan_ifname"),
			           (port < 0) || (port >= 0xffff) ? 0 : port, /* 0 - means random port (feature applied as minidlna patch) */
			           dbdir ? : "/var/lib/minidlna",
			           nvram_get_int("ms_tivo") ? "yes" : "no",
			           nvram_get_int("ms_stdlna") ? "yes" : "no",
			           https ? "s" : "", nvram_safe_get("lan_ipaddr"), nvram_safe_get(https ? "https_lanport" : "http_lanport"),
			           nvram_get_int("ms_autoscan") ? "yes" : "no",
			           serial,
			           uuident,
			           tomato_version,
			           nvram_safe_get("ms_custom"));

			/* media directories */
			buf = strdup(nvram_safe_get("ms_dirs"));
			if (buf) {
				if (*buf) {
					/* path<restricted[A|V|P|] */
					p = buf;
					while ((q = strsep(&p, ">")) != NULL) {
						if ((vstrsep(q, "<", &path, &restricted) < 1) || (!path) || (!*path))
							continue;

						fprintf(f, "media_dir=%s%s%s\n",
							restricted ? : "", (restricted && *restricted) ? "," : "", path);
					}
				}
				free(buf);
			}
			fclose(f);
		}
		else {
			logerr(__FUNCTION__, __LINE__, conf_file);
			return;
		}
	}

	index = 0;
	argv[index++] = "minidlna";
	argv[index++] = "-f";
	argv[index++] = conf_file;

	if (nvram_get_int("ms_rescan")) { /* rescan on the next run? */
		argv[index++] = "-R";
		nvram_unset("ms_rescan");
	}
	else if (nvram_get_int("ms_sas")) { /* scan media at startup? */
		if (once)
			argv[index++] = "-r";
	}
	else {
		once = 0;
	}

	argv[index++] = "-P";
	argv[index++] = "/var/run/minidlna.pid";

	if (nvram_get_int("ms_debug"))
		argv[index++] = "-v";

	argv[index] = NULL;

	ret = _eval(argv, NULL, 0, &pid);
	sleep(1);

	if ((pidof("minidlna") > 0) && !ret)
		once = 0;
	else
		logmsg(LOG_ERR, "starting minidlna failed ...");
}

static void stop_media_server(void)
{
	if (serialize_restart("minidlna", 0))
		return;

	if (pidof("minidlna") > 0)
		killall_tk_period_wait("minidlna", 50);

	/* clean-up */
	eval("rm", "-rf", "/var/run/minidlna");
}
#endif /* TCONFIG_MEDIA_SERVER */

#ifdef TCONFIG_HAVEGED
void start_haveged(void)
{
	pid_t pid;
	char *cmd_argv[] = { "haveged",
	                     "-r", "0",             /* 0 = run as daemon */
	                     "-w", "1024",          /* write_wakeup_threshold [bits] */
#ifndef TOMATO64
#ifdef TCONFIG_BCMARM /* it has to be checkd for all MIPS routers */
	                     "-d", "32",            /* data cache size [KB] - fallback to 16 */
	                     "-i", "32",            /* instruction cache size [KB] - fallback to 16 */
#endif
#endif /* TOMATO64 */
	                     NULL };

	if (serialize_restart("haveged", 1))
		return;

	_eval(cmd_argv, NULL, 0, &pid);
}

void stop_haveged(void)
{
	if (serialize_restart("haveged", 0))
		return;

	if (pidof("haveged") > 0)
		killall_tk_period_wait("haveged", 50);
}
#endif /* TCONFIG_HAVEGED */

#ifdef TCONFIG_USB
static void start_nas_services(void)
{
	if (nvram_get_int("g_upgrade") || nvram_get_int("g_reboot"))
		return;

	if (getpid() != 1) {
		start_service("usbapps");
		return;
	}

#ifdef TCONFIG_SAMBASRV
	start_samba(0);
#endif
#ifdef TCONFIG_FTP
	start_ftpd(0);
#endif
#ifdef TCONFIG_MEDIA_SERVER
	start_media_server(0);
#endif
}

static void stop_nas_services(void)
{
	if (getpid() != 1) {
		stop_service("usbapps");
		return;
	}

#ifdef TCONFIG_MEDIA_SERVER
	stop_media_server();
#endif
#ifdef TCONFIG_FTP
	stop_ftpd();
#endif
#ifdef TCONFIG_SAMBASRV
	stop_samba();
#endif
}

void restart_nas_services(int stop, int start)
{
	int fd = file_lock("usb");
	/* restart all NAS applications */
	if (stop)
		stop_nas_services();
	if (start)
		start_nas_services();

	file_unlock(fd);
}
#endif /* TCONFIG_USB */

/* -1 = Don't check for this program, it is not expected to be running.
 * Other = This program has been started and should be kept running.  If no
 * process with the name is running, call func to restart it.
 * Note: At startup, dnsmasq forks a short-lived child which forks a
 * long-lived (grand)child.  The parents terminate.
 * Many daemons use this technique.
 */
static void _check(pid_t pid, const char *name, void (*func)(void))
{
	if (pid == -1)
		return;

	if (pidof(name) > 0)
		return;

	logmsg(LOG_ERR, "%s terminated unexpectedly, restarting", name);
	func();

	/* force recheck in 500 msec */
	setitimer(ITIMER_REAL, &pop_tv, NULL);
}

void check_services(void)
{
	/* periodically reap any zombies */
	setitimer(ITIMER_REAL, &zombie_tv, NULL);

	/* do not restart if upgrading/rebooting */
	if (!nvram_get_int("g_upgrade") && !nvram_get_int("g_reboot")) {
		_check(pid_hotplug2, "hotplug2", start_hotplug2);

		if (!nvram_get_int("dnsmasq_norestart"))
			_check(pid_dnsmasq, "dnsmasq", start_dnsmasq);
#ifdef TCONFIG_CTRLD
		if (dns_backend_active() == DNS_BACKEND_CTRLD)
			_check(pid_ctrld, "ctrld", start_ctrld);
#endif

		_check(pid_crond, "crond", start_cron);
		_check(pid_igmp, "igmpproxy", start_igmp_proxy);

		if (nvram_get_int("ntp_updates") >= 1)
			_check(pid_ntpd, "ntpd", start_ntpd);
	}
}

void start_services(void)
{
	static int once = 1;

#ifdef TCONFIG_HAVEGED
	start_haveged();
#endif
#ifdef TOMATO64
	start_zram();
	start_cpufreq();
#ifdef TOMATO64_HAS_FAN
	start_fan();
#endif /* TOMATO64_HAS_FAN */
#ifdef TOMATO64_HAS_BRIDGER
	start_bridger();
#endif /* TOMATO64_HAS_BRIDGER */
#ifdef TOMATO64_HAS_MT7996APP
	start_mt7996app();
#endif /* TOMATO64_HAS_MT7996APP */
#ifdef TCONFIG_DOCKER
	start_docker(); /* returns at once: a background worker does the rest */
#endif /* TCONFIG_DOCKER */
#endif
	if (once) {
		once = 0;

		if (nvram_get_int("telnetd_eas"))
			start_telnetd();
		if (nvram_get_int("sshd_eas"))
			start_sshd();
	}
	start_dhcpc_lan(); /* start very early */
#if !defined(TOMATO64) || defined(TOMATO64_BCM53XX)
	start_nas();
#endif /* !TOMATO64 || TOMATO64_BCM53XX */
#ifdef TCONFIG_ZEBRA
	start_zebra();
#endif
#ifdef TCONFIG_SDHC
	start_mmc();
#endif
	start_dnsmasq();
#ifdef TCONFIG_MDNS
	start_mdns();
#endif
	start_cifs();
	start_httpd();
#ifdef TOMATO64_WIFI
	start_wifi(); /* Start after httpd to give hotplug time to detect PHYs */
#endif /* TOMATO64_WIFI */
#ifdef TCONFIG_NGINX
	start_nginx(0);
	start_mysql(0);
#endif
	start_cron();
#ifndef TOMATO64
#ifdef TCONFIG_BCMARM
	start_porthealth(); /* cron-based */
#endif
#endif /* TOMATO64 */
#ifdef TCONFIG_PPTPD
	start_pptpd(0);
#endif
#ifdef TCONFIG_USB
	restart_nas_services(1, 1); /* Samba, FTP and Media Server */
	notice_set("nas", "" );
#endif
#ifdef TCONFIG_SNMP
	start_snmp();
#endif
	start_tomatoanon();
#ifdef TCONFIG_TOR
	start_tor(0);
#endif
#ifdef TCONFIG_BT
	start_bittorrent(0);
#endif
#ifdef TCONFIG_NOCAT
	start_nocat();
#endif
#ifdef TCONFIG_NFS
	start_nfs();
#endif
#ifdef TCONFIG_BCMARM
	/* do LED setup for Router */
	led_setup();
#endif
	start_rstats(0);
	start_cstats(0);
#ifdef TCONFIG_FANCTRL
	start_phy_tempsense();
#endif
#if 0 /* see load_wl() for dhd_msg_level */
#ifdef TCONFIG_BCM7
	if (!nvram_get_int("debug_wireless")) { /* suppress dhd debug messages (default 0x01) */
		eval("dhd", "-i", "eth1", "msglevel", "0x00");
		eval("dhd", "-i", "eth2", "msglevel", "0x00");
		eval("dhd", "-i", "eth3", "msglevel", "0x00");
	}
#endif
#endif
#ifdef TCONFIG_BCMBSD
	start_bsd();
#endif
#ifdef TCONFIG_ROAM
	start_roamast();
#endif
#ifdef TCONFIG_IRQBALANCE
	start_irqbalance();
#endif
#ifdef TOMATO64
#ifdef TCONFIG_DOCKER
	docker_signal("services"); /* Late stacks may go now */
#endif /* TCONFIG_DOCKER */
#endif /* TOMATO64 */
}

void stop_services(void)
{
	stop_dhcpc_lan(); /* stop very early */
	clear_resolv();
	stop_rstats();
	stop_cstats();
#ifdef TOMATO64
	/*
	 * Same reason rstats/cstats are stopped here: flush what has accumulated
	 * since the last periodic save. Must happen while the bandwidth rules are
	 * still loaded - the counters live in the kernel match, not in a file -
	 * and before remove_storage_main() unmounts a USB quota_path.
	 */
	stop_quotas();
#ifdef TCONFIG_DOCKER
	stop_docker(); /* before storage is unmounted on the way down */
#endif /* TCONFIG_DOCKER */
#endif /* TOMATO64 */
#ifdef TCONFIG_FANCTRL
	stop_phy_tempsense();
#endif
#ifdef TCONFIG_BT
	stop_bittorrent();
#endif
#ifdef TCONFIG_NOCAT
	stop_nocat();
#endif
#ifdef TCONFIG_SNMP
	stop_snmp();
#endif
#ifdef TCONFIG_TOR
	stop_tor();
#endif
	stop_tomatoanon();
#ifdef TCONFIG_NFS
	stop_nfs();
#endif
#ifdef TCONFIG_MDNS
	stop_mdns();
#endif
#ifdef TCONFIG_USB
	restart_nas_services(1, 0); /* Samba, FTP and Media Server */
#endif
#ifdef TCONFIG_PPTPD
	stop_pptpd();
#endif
	stop_sched();
#ifndef TOMATO64
#ifdef TCONFIG_BCMARM
	stop_porthealth();
#endif
#endif /* TOMATO64 */
	stop_cron();
#ifdef TCONFIG_NGINX
	stop_mysql();
	stop_nginx();
#endif
#ifdef TCONFIG_SDHC
	stop_mmc();
#endif
	stop_cifs();
	stop_httpd();
	stop_dnsmasq();
#ifdef TCONFIG_ZEBRA
	stop_zebra();
#endif
#if !defined(TOMATO64) || defined(TOMATO64_BCM53XX)
	stop_nas();
#endif /* !TOMATO64 || TOMATO64_BCM53XX */
#ifdef TCONFIG_BCMBSD
	stop_bsd();
#endif
#ifdef TCONFIG_ROAM
	stop_roamast();
#endif
#ifdef TCONFIG_IRQBALANCE
	stop_irqbalance();
#endif
#ifdef TCONFIG_HAVEGED
	stop_haveged();
#endif
#ifdef TOMATO64_WIFI
	stop_wifi();
#endif /* TOMATO64_WIFI */
#ifdef TOMATO64
	stop_zram();
	stop_cpufreq();
#ifdef TOMATO64_HAS_FAN
	stop_fan();
#endif /* TOMATO64_HAS_FAN */
#ifdef TOMATO64_HAS_BRIDGER
	stop_bridger();
#endif /* TOMATO64_HAS_BRIDGER */
#ifdef TOMATO64_HAS_MT7996APP
	stop_mt7996app();
#endif /* TOMATO64_HAS_MT7996APP */
#endif
}

#include "services.h"

/* nvram "action_service" is: "service-action[-modifier]"
 * action is something like "stop" or "start" or "restart"
 * optional modifier is "c" for the "service" command-line command
 */
void exec_service(void)
{
	const int A_START = 1;
	const int A_STOP = 2;
	const int A_RESTART = 1|2;
	char buffer[128];
	char *service;
	char *act;
	char *next;
	char *modifier;
	const struct svc_entry *svc;
	int action, user;
	int act_start, act_stop;

	strlcpy(buffer, nvram_safe_get("action_service"), sizeof(buffer));
	next = buffer;

TOP:
	act = strsep(&next, ",");
	service = strsep(&act, "-");
	if (act == NULL) {
		next = NULL;
		goto CLEAR;
	}
	modifier = act;
	action = 0;
	strsep(&modifier, "-");

	logmsg(LOG_DEBUG, "*** %s: service=%s action=%s modifier=%s", __FUNCTION__, service, act, modifier ? : "");

	if (strcmp(act, "start") == 0)
		action = A_START;
	if (strcmp(act, "stop") == 0)
		action = A_STOP;
	if (strcmp(act, "restart") == 0)
		action = A_RESTART;

	act_start = action & A_START;
	act_stop  = action & A_STOP;

	user = (modifier != NULL && *modifier == 'c');

	svc = svc_find(service);
	if ((svc != NULL) && svc_exec_simple(svc, service, act_start, act_stop, user))
		goto CLEAR;

#ifdef TOMATO64
	if (strcmp(service, "wifi") == 0) {
		if (strcmp(act, "reload") == 0) {
			reload_wifi();
		}
		else {
			if (act_stop) stop_wifi();
			if (act_start) start_wifi();
		}
		goto CLEAR;
	}
#endif /* TOMATO64 */

	logmsg(LOG_WARNING, "no such service: %s", service);

CLEAR:
	if (next)
		goto TOP;

	/* some functions check action_service and must be cleared at end */
	nvram_set("action_service", "");

	/* force recheck in 500 msec */
	setitimer(ITIMER_REAL, &pop_tv, NULL);
}

static void do_service(const char *name, const char *action, int user)
{
	int n;
	char s[64], t[64];

	snprintf(t, sizeof(t), "%s", nvram_safe_get("action_service"));

	logmsg(LOG_DEBUG, "*** %s: IN name: %s action: %s user: %d", __FUNCTION__, name, action, user);

	n = 200;
	while (!nvram_match("action_service", "")) { /* wait until nvram 'action_service' is empty (max 20 seconds when not user, user can wait indefinitely [??]) */
		if (user) {
			putchar('*');
			fflush(stdout);
		}
		else if (--n < 0)
			break;

		usleep(100 * 1000); /* microseconds => 0,1s  */
	}

	snprintf(s, sizeof(s), "%s-%s%s", name, action, (user ? "-c" : ""));
	nvram_set("action_service", s); /* set new service to execute (for exec_service) */

	if (n < 190) /* log only above 1 sec */
		logmsg(LOG_DEBUG, "*** %s: waited %d second(s) for 'action_service' to be empty [%s] - [%s]", __FUNCTION__, ((200 - n) / 10), t, s);

	logmsg(LOG_DEBUG, "*** %s: setting new 'action_service': [%s]", __FUNCTION__, s);

	if (nvram_get_int("debug_rc_svc")) {
		nvram_unset("debug_rc_svc");
		exec_service();
	}
	else
		kill(1, SIGUSR1);

	n = 200;
	while (nvram_match("action_service", s)) { /* wait until nvram 'action_service' is not equal 'name' (max 20 seconds when not user, user can wait indefinitely[??]) */
		if (user) {
			putchar('.');
			fflush(stdout);
		}
		else if (--n < 0)
			break;

		usleep(100 * 1000); /* microseconds => 0,1s  */
	}

	if (n < 190) /* log only above 1 sec */
		logmsg(LOG_DEBUG, "*** %s: OUT waited %d second(s) for execution of 'action_service': [%s]", __FUNCTION__, ((200 - n) / 10), s);
}

static int svc_num_suffix_max(unsigned char flags)
{
	if (flags & SVCF_MWAN_SUF)
		return MWAN_MAX;
#ifdef TCONFIG_OPENVPN
	if (flags & SVCF_OVPNC_SUF)
		return OVPN_CLIENT_COUNT;

	if (flags & SVCF_OVPNS_SUF)
		return OVPN_SERVER_COUNT;
#endif
#ifdef TCONFIG_WIREGUARD
	if (flags & SVCF_WG_SUF)
		return WG_INTERFACE_COUNT - 1;
#endif

	return -1;
}

static int svc_num_suffix_ok(const char *s, unsigned char flags, unsigned char min)
{
	const char *p;
	int n;
	int max;

	if (*s == '\0')
		return 0;

	for (p = s; *p; p++) {
		if ((*p < '0') || (*p > '9'))
			return 0;
	}

	n = atoi(s);
	if (n < min)
		return 0;

	max = svc_num_suffix_max(flags);
	if ((max >= 0) && (n > max))
		return 0;

	return 1;
}

static int svc_match(const struct svc_entry *e, const char *name)
{
	const char *suffix;
	int len;

	if (!(e->flags & SVCF_PREFIX))
		return (strcmp(name, e->name) == 0);

	len = strlen(e->name);
	if (strncmp(name, e->name, len) != 0)
		return 0;

	suffix = name + len;
	if (e->flags & SVCF_NUM_SUF)
		return svc_num_suffix_ok(suffix, e->flags, e->arg);

	return 1;
}

static const struct svc_entry *svc_find(const char *name)
{
	int i;

	for (i = 0; svc_table[i].name; i++) {
		if (svc_match(&svc_table[i], name))
			return &svc_table[i];
	}

	return NULL;
}

static void stop_network(void)
{
#ifdef TCONFIG_USB
	stop_nas_services();
#endif
#ifdef TCONFIG_PPPRELAY
	stop_pppoerelay();
#endif
	stop_httpd();
#ifdef TOMATO64_WIFI
	stop_wifi();
#endif /* TOMATO64_WIFI */
#ifdef TCONFIG_MDNS
	stop_mdns();
#endif
	stop_dnsmasq();
#if !defined(TOMATO64) || defined(TOMATO64_BCM53XX)
	stop_nas();
#endif /* !TOMATO64 || TOMATO64_BCM53XX */
	stop_wan();
	stop_arpbind();
	stop_lan();
	stop_vlan();
}

static void start_network(void)
{
	start_vlan();
	start_lan();
	start_arpbind();
#if !defined(TOMATO64) || defined(TOMATO64_BCM53XX)
	start_nas();
#endif /* !TOMATO64 || TOMATO64_BCM53XX */
	start_dnsmasq();
#ifdef TCONFIG_MDNS
	start_mdns();
#endif
	start_httpd();
#ifdef TOMATO64_WIFI
	start_wifi();
#endif /* TOMATO64_WIFI */
#if !defined(TOMATO64) || defined(TOMATO64_BCM53XX)
	start_wl();
#endif /* !TOMATO64 || TOMATO64_BCM53XX */
#ifdef TCONFIG_USB
	start_nas_services();
#endif
	/* last one as ssh, telnet, httpd, samba, etc can fail to load until start_wan_done */
	start_wan();
}

static int svc_exec_simple(const struct svc_entry *svc, const char *service, int act_start, int act_stop, int user)
{
	const struct svc_op *op;
	char ifname[16];
	char stp[16];
	int i;
	int n;
	unsigned int mwan_num = mwan_active_num();
	unsigned int mwan_configured = mwan_configured_num();

	if ((svc == NULL) || (svc->op == SVCOP_NONE))
		return 0;

	if (svc->op & SVCOP_SPECIAL) {
		switch (svc->op) {
		case SVCOP_ADMIN:
			if (act_stop) {
				if (!svc->arg)
					stop_sshd();
				stop_telnetd();
				stop_httpd();
			}
			if (act_start) {
				stop_httpd();
				start_httpd();
				if (!svc->arg)
					create_passwd();
				if (nvram_get_int("telnetd_eas"))
					start_telnetd();
				if (nvram_get_int("sshd_eas") && !svc->arg)
					start_sshd();
			}
			restart_firewall(); /* always restart */
			return 1;
#ifdef TCONFIG_USB
		case SVCOP_USB:
			if (act_stop)
				stop_usb();
			if (act_start) {
				start_usb();
				/* restart Samba and ftp since they may be killed by stop_usb() */
				restart_nas_services(1, 1);
				/* remount all partitions by simulating hotplug event */
				add_remove_usbhost("-1", 1);
			}
			return 1;
#endif
		case SVCOP_NET:
			if (act_stop)
				stop_network();
			if (act_start)
				start_network();
			return 1;
		case SVCOP_UPGRADE:
			if (act_start) {
				nvram_set("g_upgrade", "1");

				if (nvram_get_int("webmon_bkp"))
					xstart("/usr/sbin/webmon_bkp", "hourly"); /* make a copy before upgrade */

#ifdef TOMATO64
				run_nvscript("script_shut", "upgrade", 10);
#endif /* TOMATO64 */

				stop_sched();
				stop_cron();
#ifdef TCONFIG_NGINX
				stop_mysql();
				stop_nginx();
#endif
#ifdef TCONFIG_NFS
				stop_nfs();
#endif
#ifdef TCONFIG_USB
				restart_nas_services(1, 0); /* Samba, FTP and Media Server */
#endif
#ifdef TCONFIG_BT
				stop_bittorrent();
#endif
#ifdef TCONFIG_NOCAT
				stop_nocat();
#endif
#ifdef TCONFIG_TOR
				stop_tor();
#endif
				killall("rstats", SIGTERM);
				killall("cstats", SIGTERM);
#ifndef TOMATO64
				killall("buttons", SIGTERM);
#endif /* TOMATO64 */
#ifdef TCONFIG_UPNP
				stop_upnp();
#endif /* TCONFIG_UPNP */
				if (!nvram_get_int("remote_upgrade")) {
					killall("xl2tpd", SIGTERM);
					killall("pppd", SIGTERM);
					stop_dnsmasq();
					killall("udhcpc", SIGTERM);
					stop_wan();
				}
#ifdef TCONFIG_ADBLOCK
				else
					stop_adblock();
#endif

#ifdef TCONFIG_SNMP
				stop_snmp();
#endif
				stop_tomatoanon();
#ifdef TCONFIG_ZEBRA
				stop_zebra();
#endif
#ifdef TCONFIG_IRQBALANCE
				stop_irqbalance();
#endif
#ifdef TCONFIG_MDNS
				stop_mdns();
#endif
#ifdef TCONFIG_HAVEGED
				stop_haveged();
#endif
				stop_jffs2();
#ifdef TOMATO64_HAS_UBI_SYSUPGRADE
				/*
				 * OpenWrt sysupgrade (stage2) owns the flash and reboot on these
				 * devices; httpd never reaches finalize_upgrade(). Keep the
				 * pre-flash teardown here, as before upgradefinalize existed.
				 */
				remove_conntrack();
				stop_syslog();
				sleep(1);
#ifdef TCONFIG_USB
				remove_storage_main(1);
				stop_usb();
#endif /* TCONFIG_USB */
#endif /* TOMATO64_HAS_UBI_SYSUPGRADE */
			}
			return 1;
		case SVCOP_UPGRADE_FINALIZE:
			if (act_start) {
				/*
				 * Keep the client-facing network alive through upgrade-start so
				 * httpd can finish the reboot response. Tear it down only after
				 * web_close(), immediately before the MTD write.
				 */
				if (nvram_get_int("remote_upgrade")) {
					killall("xl2tpd", SIGTERM);
					killall("pppd", SIGTERM);
					stop_dnsmasq();
					killall("udhcpc", SIGTERM);
					stop_wan();
				}

				remove_conntrack();

				/*
				 * Stop wireless before USB on all builds. Some MIPS models use
				 * wl_high through USBAP, and wireless shutdown may still emit
				 * useful diagnostics, so keep syslog alive until it completes.
				 */
#if !defined(TOMATO64) || defined(TOMATO64_BCM53XX)
				stop_wireless();
				sleep(1);
#endif /* !TOMATO64 || TOMATO64_BCM53XX */

				stop_syslog();
				sleep(1);
				sync();

#ifdef TCONFIG_USB
				/* Unmount storage only after wireless and logging are down. */
				remove_storage_main(1);
				stop_usb();
#endif
				sync();
			}
			return 1;
		case SVCOP_FIREWALL:
			if (act_stop) {
				stop_firewall();
				stop_igmp_proxy();
				stop_udpxy();
			}
			if (act_start) {
				start_firewall();
				start_igmp_proxy();
				start_udpxy();
			}
			return 1;
		case SVCOP_RESTRICT:
			if (act_stop)
				stop_firewall();

			if (act_start) {
				i = nvram_get_int("rrules_radio"); /* -1 = not used, 0 = enabled by rule, 1 = disabled by rule */

				start_firewall();

				/* if radio was disabled by access restriction, but no rule is handling it now, enable it */
				if (i == 1) {
					if (nvram_get_int("rrules_radio") < 0)
						eval("radio", "on");
				}
			}
			return 1;
		case SVCOP_BWLIMIT:
			if (act_stop) {
				stop_bwlimit();
#ifdef TCONFIG_NOCAT
				stop_nocat();
#endif
			}
			if (act_start) {
				start_bwlimit();
#ifdef TCONFIG_NOCAT
				start_nocat();
#endif
			}
			restart_firewall(); /* always restart */
			return 1;
		case SVCOP_QOS:
			if (act_stop) {
				for (i = 1; i <= (int)mwan_configured; i++) {
					get_wan_prefix(i, ifname, sizeof(ifname));
					stop_qos(ifname);
				}
			}
			restart_firewall(); /* always restart - before start_qos(), it finds the classes in use */
			if (act_start) {
				for (i = 1; i <= (int)mwan_num; i++) {
					get_wan_prefix(i, ifname, sizeof(ifname));
					if ((check_wanup(ifname)) || (i == 1))
						start_qos(ifname);
				}
				if (nvram_get_int("qos_reset"))
					f_write_string("/proc/net/clear_marks", "1", 0, 0);
			}
			return 1;
		case SVCOP_ROUTING:
			if (act_stop) {
#ifdef TCONFIG_ZEBRA
				stop_zebra();
#endif
				do_static_routes(0); /* remove old '_saved' */
				for (i = 0; i < BRIDGE_COUNT; i++) {
					char *lan_ifname = bridge_nvram_get(i, "ifname", ifname, sizeof(ifname));

					if ((i == 0) || *lan_ifname)
						eval("brctl", "stp", lan_ifname, "0");
				}
			}
			if (act_start) {
				do_static_routes(1); /* add new */
#ifdef TCONFIG_ZEBRA
				start_zebra();
#endif
				for (i = 0; i < BRIDGE_COUNT; i++) {
					char *lan_ifname = bridge_nvram_get(i, "ifname", ifname, sizeof(ifname));

					if ((i == 0) || *lan_ifname)
						eval("brctl", "stp", lan_ifname, bridge_nvram_get(i, "stp", stp, sizeof(stp)));
				}
			}
			restart_firewall(); /* always restart */
			return 1;
#ifdef TCONFIG_CTRLD
		case SVCOP_CTRLD:
			if (act_stop)
				stop_ctrld();
			if (act_start && !nvram_get_int("g_upgrade"))
				start_ctrld();
			return 1;
#endif
		case SVCOP_DNSMASQ:
			if (svc->arg) {
				if (act_start)
					reload_dnsmasq();
				return 1;
			}
			if (act_stop)
				stop_dnsmasq();
			if (act_start && !nvram_get_int("g_upgrade")) {
				dns_to_resolv();
				start_dnsmasq();
				mwan_dns_rules_refresh();
			}
			return 1;
		case SVCOP_LOGGING:
			if (act_stop)
				stop_syslog();
			if (act_start)
				start_syslog();
			if (!user) { /* always restarted except from "service" command */
				stop_cron();
				start_cron();
				restart_firewall();
			}
			return 1;
		case SVCOP_CTNF:
			if (act_start) {
				setup_conntrack();
				restart_firewall();
			}
			return 1;
#if !defined(TOMATO64) || defined(TOMATO64_BCM53XX)
		case SVCOP_WIRELESS: /* for tomato user --> 'service wl start' will restart wl allways (failsafe, even if wl was not stopped!) */
			if (act_stop)
				stop_wireless();
			if (act_start)
				restart_wireless();
			return 1;
		case SVCOP_WLGUI: /* for GUI to restart wireless (only stop wl once!) */
			if (act_stop)
				stop_wireless();
			if (act_start)
				start_wireless();
			return 1;
		case SVCOP_NAS:
			if (act_stop)
				stop_nas();
			if (act_start) {
				start_nas();
				start_wl();
			}
			return 1;
#endif /* !TOMATO64 || TOMATO64_BCM53XX */
#ifdef TCONFIG_USB
		case SVCOP_USBAPPS:
			if (act_stop)
				stop_nas_services();
			if (act_start)
				start_nas_services();
			return 1;
#endif
#ifdef TCONFIG_SAMBASRV
		case SVCOP_SAMBA:
			if (act_stop)
				stop_samba();
			if (act_start) {
				create_passwd();
				stop_dnsmasq();
				start_dnsmasq();
				start_samba(svc->arg);
			}
			return 1;
#endif
		case SVCOP_RSTATS:
			if (act_stop)
				stop_rstats();
			if (act_start)
				start_rstats(svc->arg);
			return 1;
		case SVCOP_CSTATS:
			if (act_stop)
				stop_cstats();
			if (act_start)
				start_cstats(svc->arg);
			return 1;
#ifdef TCONFIG_ADBLOCK
		case SVCOP_ADBLOCK:
			if (act_stop)
				stop_adblock();
			if (act_start)
				start_adblock(svc->arg);
			return 1;
#endif
#ifdef TCONFIG_UPNP
		case SVCOP_UPNP:
			if (act_stop)
				stop_upnp();
			restart_firewall();
			if (act_start)
				start_upnp();
			return 1;
#endif /* TCONFIG_UPNP */
#ifdef TCONFIG_BT
		case SVCOP_BITTORRENT:
			if (act_stop)
				stop_bittorrent();
			if (act_start)
				start_bittorrent(svc->arg);
			return 1;
#endif
#ifdef TCONFIG_FTP
		case SVCOP_FTPD:
			if (act_stop)
				stop_ftpd();
			setup_conntrack();
			if (act_start)
				start_ftpd(svc->arg);
			return 1;
#endif
#ifdef TCONFIG_MEDIA_SERVER
		case SVCOP_MEDIA:
			if (act_stop)
				stop_media_server();
			if (act_start)
				start_media_server(svc->arg);
			return 1;
#endif
#ifdef TCONFIG_TINC
		case SVCOP_TINC:
			if (act_stop)
				stop_tinc();
			if (act_start)
				start_tinc(svc->arg);
			return 1;
#endif
#ifdef TCONFIG_NGINX
		case SVCOP_NGINX:
			if (act_stop)
				stop_nginx();
			if (act_start)
				start_nginx(svc->arg);
			return 1;
		case SVCOP_MYSQL:
			if (act_stop)
				stop_mysql();
			if (act_start)
				start_mysql(svc->arg);
			return 1;
#endif
#ifdef TCONFIG_PPTPD
		case SVCOP_PPTPD:
			if (act_stop)
				stop_pptpd();
			if (act_start)
				start_pptpd(svc->arg);
			return 1;
#endif
#ifdef TCONFIG_TOR
		case SVCOP_TOR:
			/* Internal GUI action: request a fresh Tor identity without restarting Tor. */
			if (strcmp(service, "tor_newnym") == 0) {
				if (act_start)
					tor_newnym();
				return 1;
			}

			if (act_stop)
				stop_tor();
			if (act_start)
				start_tor(svc->arg);

			if (act_start || act_stop)
				tor_runtime_set(act_start ? 1 : 0);

			restart_firewall();
			return 1;
#endif
#ifdef TCONFIG_OPENVPN
		case SVCOP_VPNCLIENT:
			n = atoi(service + 9);
			if (act_stop)
				stop_ovpn_client(n);
			if (act_start)
				start_ovpn_client(n);
			return 1;
		case SVCOP_VPNSERVER:
			n = atoi(service + 9);
			if (act_stop)
				stop_ovpn_server(n);
			if (act_start)
				start_ovpn_server(n);
			return 1;
#endif
#ifdef TCONFIG_WIREGUARD
		case SVCOP_WIREGUARD:
			n = atoi(service + 9);
			if (act_stop)
				stop_wireguard(n);
			if (act_start)
				start_wireguard(n);
			return 1;
#endif
		case SVCOP_DHCPC_WAN:
			n = (service[9] == '\0') ? 1 : atoi(service + 9);
			snprintf(ifname, sizeof(ifname), (n == 1 ? "wan" : "wan%d"), n);
			if (act_stop)
				stop_dhcpc(ifname);
			if (act_start)
				start_dhcpc(ifname);
			return 1;
		case SVCOP_WAN:
			if (act_stop)
				stop_wan();
			if (act_start) {
				rename("/tmp/ppp/wan_log", "/tmp/ppp/wan_log.~");
				start_wan();
				for (i = 1; i <= (int)mwan_num; i++) {
					get_wan_prefix(i, ifname, sizeof(ifname));
					sleep(5);
					force_to_dial(ifname);
				}
			}
			return 1;
		case SVCOP_WAN_IF:
			n = atoi(service + 3);
			snprintf(ifname, sizeof(ifname), (n == 1 ? "wan" : "wan%d"), n);
			if (act_stop)
				stop_wan_if(ifname);
			if (act_start) {
				start_wan_if(ifname);
				sleep(5);
				force_to_dial(ifname);
			}
			return 1;
		}
		return 0;
	}

	if (svc->op >= SVCOP_MAX)
		return 0;

	op = &svc_ops[svc->op];

	if (act_stop && (op->stop != NULL))
		op->stop();
	if (act_start && (op->start != NULL))
		op->start();

	return 1;
}

#ifdef TCONFIG_WIREGUARD
static int svc_wireguard_status(const char *name)
{
	char iface[8];
	int unit;

	unit = atoi(name + 9);
	snprintf(iface, sizeof(iface), "wg%d", unit);

	if (wg_status(iface)) {
		printf("%s: running (%s)\n", name, iface);
		return 0;
	}

	printf("%s: stopped (%s)\n", name, iface);
	return 1;
}
#endif

#ifdef TOMATO64
/* daemons started by start_wifi.sh; all of them must run for WiFi to work */
static const char * const wifi_proc_name[] = {
	"ubusd",
	"netifd",
	"wpa_supplicant",
	"hostapd",
	"hostapd_cli",
	NULL
};

static int svc_wifi_status(const char *name)
{
	pid_t pid[sizeof(wifi_proc_name) / sizeof(wifi_proc_name[0])];
	int i;
	int total = 0;
	int running = 0;

	for (i = 0; wifi_proc_name[i]; i++) {
		pid[i] = pidof(wifi_proc_name[i]);
		if (pid[i] > 0)
			running++;
		total++;
	}

	if (running == total)
		printf("%s: running (%d/%d daemons)\n", name, running, total);
	else if (running == 0)
		printf("%s: stopped\n", name);
	else
		printf("%s: degraded (%d/%d daemons running)\n", name, running, total);

	for (i = 0; i < total; i++) {
		if (pid[i] > 0)
			printf("  %s: running (pid %d)\n", wifi_proc_name[i], (int)pid[i]);
		else
			printf("  %s: stopped\n", wifi_proc_name[i]);
	}

	return (running == total) ? 0 : 1;
}
#endif /* TOMATO64 */

static const char *svc_proc_name_for(const struct svc_entry *e, const char *name)
{
	if ((e == NULL) || (e->flags & SVCF_NO_STATUS) || (e->proc == P_NONE))
		return NULL;

	if (e->proc == P_SELF)
		return name;

	if (e->proc >= P_MAX)
		return NULL;

	return svc_proc_name[e->proc];
}

static void svc_list(void)
{
	int i;
	int n;
	int max;
	int first;

	first = 1;

	for (i = 0; svc_table[i].name; i++) {
		if (!(svc_table[i].flags & SVCF_LIST))
			continue;

		if ((svc_table[i].flags & SVCF_PREFIX) && (svc_table[i].flags & SVCF_NUM_SUF)) {
			max = svc_num_suffix_max(svc_table[i].flags);
			if (max < svc_table[i].arg)
				continue;

			for (n = svc_table[i].arg; n <= max; n++) {
				if (first)
					first = 0;
				else
					putchar(' ');

				printf("%s%d", svc_table[i].name, n);
			}
			continue;
		}

		if (first)
			first = 0;
		else
			putchar(' ');

		fputs(svc_table[i].name, stdout);
	}

	putchar('\n');
}

static int svc_bool_status(const char *name, int running)
{
	if (running) {
		printf("%s: running\n", name);
		return 0;
	}

	printf("%s: stopped\n", name);

	return 1;
}

static int svc_status(const char *name)
{
	const struct svc_entry *e;
	const char *proc;
	pid_t pid;

	e = svc_find(name);

	if (e != NULL) {
		switch (e->op) {
		case SVCOP_BWLIMIT:
			return svc_bool_status(name, bwlimit_status());
		case SVCOP_QOS:
			return svc_bool_status(name, qos_status());
		}
	}

#ifdef TCONFIG_WIREGUARD
	if ((e != NULL) && (e->proc == P_WIREGUARD))
		return svc_wireguard_status(name);
#endif
#ifdef TOMATO64
	if ((e != NULL) && (e->proc == P_WIFI))
		return svc_wifi_status(name);
#endif /* TOMATO64 */
	proc = svc_proc_name_for(e, name);

	if (proc == NULL) {
		printf("%s: no process status available\n", name);
		return 0;
	}

	pid = pidof(proc);
	if (pid > 0) {
		printf("%s: running (pid %d)\n", name, (int)pid);
		return 0;
	}

	printf("%s: stopped\n", name);

	return 1;
}

static void svc_help(const char *prog)
{
	printf(
		"Usage:  %s <service> start|stop|restart|status\n"
		"        %s list\n"
		"        %s help\n"
		"\n"
		"  start    Start the service\n"
		"  stop     Stop the service\n"
		"  restart  Restart the service\n"
		"  status   Show runtime status when available\n"
		"  list     Show public service names\n",
		prog, prog, prog);
}

int service_main(int argc, char *argv[])
{
	const struct svc_entry *svc;
	const char *action;

	if ((argc < 2) || (strcmp(argv[1], "help") == 0)) {
		svc_help(argv[0]);
		return 0;
	}

	if ((argc == 2) && (strcmp(argv[1], "list") == 0)) {
		svc_list();
		return 0;
	}

	if (argc != 3)
		usage_exit(argv[0], "<service> <action> | list | help");

	svc = svc_find(argv[1]);
	if (svc == NULL) {
		fprintf(stderr, "%s: unknown service '%s'\n", argv[0], argv[1]);
		return 1;
	}

	action = argv[2];
	if (strcmp(action, "status") == 0)
		return svc_status(argv[1]);

	if ((strcmp(action, "start") != 0) && (strcmp(action, "stop") != 0) && (strcmp(action, "restart") != 0)) {
		fprintf(stderr, "%s: unknown action '%s'\n", argv[0], action);
		return 1;
	}

	do_service(argv[1], action, 1);
	printf("\nDone.\n");

	return 0;
}

void start_service(const char *name)
{
	do_service(name, "start", 0);
}

void stop_service(const char *name)
{
	do_service(name, "stop", 0);
}

#ifdef TCONFIG_BCMBSD
void start_bsd(void)
{
	int ret;
	int bsd_enable = nvram_get_int("smart_connect_x");

#ifdef TOMATO64_BCM53XX
	/* bsd only knows wl.ko's radios: not while b43-next has them */
	if (nvram_get_int("wifi_phy_count_expected") > 0)
		bsd_enable = 0;
#endif /* TOMATO64_BCM53XX */

	/* only if enabled */
	if (bsd_enable) {
		add_bsd_defaults(); /* add bsd nvram values only if feature is enabled! */

		/* band steering settings corrections, because 5 GHz module is the first one */
		switch (get_model()) {
			case MODEL_EA6350v1: /* EA6200 */
				if (nvram_match("boardnum", "20140309")) {
					/* nothing to do for EA6350v1 */
					break;
				}
				/* fall through */
			case MODEL_F9K1113v2:
			case MODEL_F9K1113v2_20X0: /* version 2000 and 2010 */
			case MODEL_R1D:
				nvram_set("wl1_bsd_steering_policy", "0 5 3 -52 0 110 0x22");
				nvram_set("wl0_bsd_steering_policy", "80 5 3 -82 0 0 0x20");
				nvram_set("wl1_bsd_sta_select_policy", "10 -52 0 110 0 1 1 0 0 0 0x122");
				nvram_set("wl0_bsd_sta_select_policy", "10 -82 0 0 0 1 1 0 0 0 0x20");
				nvram_set("wl1_bsd_if_select_policy", "eth1");
				nvram_set("wl0_bsd_if_select_policy", "eth2");
				nvram_set("wl1_bsd_if_qualify_policy", "0 0x0");
				nvram_set("wl0_bsd_if_qualify_policy", "60 0x0");
				break;
			default:
				/* nothing to do right now */
				break;
		}
	}

	stop_bsd();

	if (!bsd_enable) {
		logmsg(LOG_INFO, "wireless band steering disabled");
		return;
	}
	else
		ret = eval("/usr/sbin/bsd");

	if (ret)
		logmsg(LOG_ERR, "starting wireless band steering failed ...");
	else
		logmsg(LOG_INFO, "wireless band steering is started");
}

void stop_bsd(void)
{
	killall_tk_period_wait("bsd", 50);

	logmsg(LOG_INFO, "wireless band steering is stopped");
}
#endif /* TCONFIG_BCMBSD */

#ifdef TCONFIG_ROAM
#define TOMATO_WLIF_MAX 4

void stop_roamast(void)
{
	killall_tk_period_wait("roamast", 50);

	logmsg(LOG_INFO, "wireless roaming assistant is stopped");
}

void start_roamast(void)
{
	char *cmd[] = {"roamast", NULL};
	pid_t pid;
	int i;

	stop_roamast();

	for (i = 0; i < TOMATO_WLIF_MAX; i++) {
		if (nvram_get_int(wl_nvname("user_rssi", i, 0)) != 0) {
			_eval(cmd, NULL, 0, &pid);
			logmsg(LOG_INFO, "wireless roaming assistant is started");
			break;
		}
	}
}
#endif /* TCONFIG_ROAM */
