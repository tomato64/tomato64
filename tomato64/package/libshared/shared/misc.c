/*
 *
 * Tomato Firmware
 * Copyright (C) 2006-2009 Jonathan Zarate
 *
 * Fixes/updates (C) 2018 - 2026 pedro
 * https://freshtomato.org/
 *
 */


#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/stat.h>
#include <stdarg.h>
#include <syslog.h>
#include <sys/ioctl.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <sys/sysinfo.h>
#include <sys/types.h>
#include <sys/wait.h>

#include <bcmnvram.h>
#include <bcmdevs.h>
#include <wlutils.h>

#include "shutils.h"
#include "shared.h"
#ifdef TOMATO64
#include <limits.h>
#endif /* TOMATO64 */

/* needed by logmsg() */
#define LOGMSG_DISABLE	DISABLE_SYSLOG_OS
#define LOGMSG_NVDEBUG	"misc_debug"


/*
 * Formats the numeric suffix used by the lan/lanN bridge namespace.
 *
 * @param bridge       bridge index; bridge 0 maps to an empty suffix
 * @param suffix       destination buffer
 * @param suffix_size  size of the destination buffer
 */
void get_bridge_suffix(unsigned int bridge, char *suffix, const size_t suffix_size)
{
	if (bridge == 0)
		suffix[0] = '\0';
	else
		snprintf(suffix, suffix_size, "%u", bridge);
}

/*
 * Builds an NVRAM key from an existing namespace prefix and variable suffix.
 *
 * @param prefix    existing namespace prefix, for example "wan2" or "pptpc"
 * @param suffix    NVRAM variable suffix without the separating underscore
 * @param key       destination buffer receiving the complete NVRAM key
 * @param key_size  size of the key buffer
 */
static void get_prefix_nvram_key(const char *prefix, const char *suffix, char *key, const size_t key_size)
{
	snprintf(key, key_size, "%s_%s", prefix, suffix);
}

/*
 * Reads an NVRAM value from an existing namespace prefix.
 *
 * @param prefix    existing namespace prefix
 * @param suffix    NVRAM variable suffix without the separating underscore
 * @param key       scratch buffer receiving the complete NVRAM key
 * @param key_size  size of the key buffer
 * @return          value returned by nvram_safe_get(); never NULL
 */
char *prefix_nvram_get(const char *prefix, const char *suffix, char *key, const size_t key_size)
{
	get_prefix_nvram_key(prefix, suffix, key, key_size);
	return nvram_safe_get(key);
}

/*
 * Sets an NVRAM value in an existing namespace prefix.
 *
 * @param prefix    existing namespace prefix
 * @param suffix    NVRAM variable suffix without the separating underscore
 * @param value     value passed to nvram_set()
 * @param key       scratch buffer receiving the complete NVRAM key
 * @param key_size  size of the key buffer
 */
void prefix_nvram_set(const char *prefix, const char *suffix, const char *value, char *key, const size_t key_size)
{
	get_prefix_nvram_key(prefix, suffix, key, key_size);
	nvram_set(key, value);
}

/*
 * Removes an NVRAM value from an existing namespace prefix.
 *
 * @param prefix    existing namespace prefix
 * @param suffix    NVRAM variable suffix without the separating underscore
 * @param key       scratch buffer receiving the complete NVRAM key
 * @param key_size  size of the key buffer
 */
void prefix_nvram_unset(const char *prefix, const char *suffix, char *key, const size_t key_size)
{
	get_prefix_nvram_key(prefix, suffix, key, key_size);
	nvram_unset(key);
}

/*
 * Compares an NVRAM value in an existing namespace prefix.
 *
 * @param prefix    existing namespace prefix
 * @param suffix    NVRAM variable suffix without the separating underscore
 * @param value     comparison value passed to nvram_match()
 * @param key       scratch buffer receiving the complete NVRAM key
 * @param key_size  size of the key buffer
 * @return          result returned by nvram_match()
 */
int prefix_nvram_match(const char *prefix, const char *suffix, const char *value, char *key, const size_t key_size)
{
	get_prefix_nvram_key(prefix, suffix, key, key_size);
	return nvram_match(key, value);
}

/*
 * Reads an integer NVRAM value from an existing namespace prefix.
 *
 * @param prefix    existing namespace prefix
 * @param suffix    NVRAM variable suffix without the separating underscore
 * @param key       scratch buffer receiving the complete NVRAM key
 * @param key_size  size of the key buffer
 * @return          integer value returned by nvram_get_int()
 */
int prefix_nvram_get_int(const char *prefix, const char *suffix, char *key, const size_t key_size)
{
	get_prefix_nvram_key(prefix, suffix, key, key_size);
	return nvram_get_int(key);
}

/*
 * Formats the bridge NVRAM namespace prefix.
 *
 * @param bridge       bridge index; bridge 0 maps to "lan"
 * @param prefix       destination buffer
 * @param prefix_size  size of the destination buffer
 */
void get_bridge_prefix(unsigned int bridge, char *prefix, const size_t prefix_size)
{
	if (bridge == 0)
		strlcpy(prefix, "lan", prefix_size);
	else
		snprintf(prefix, prefix_size, "lan%u", bridge);
}

/*
 * Builds a bridge-scoped NVRAM key using the lan/lanN naming convention.
 *
 * @param bridge    bridge index; bridge 0 uses the unsuffixed lan namespace
 * @param suffix    NVRAM variable suffix without the separating underscore
 * @param key       destination buffer receiving the complete NVRAM key
 * @param key_size  size of the key buffer
 */
void get_bridge_nvram_key(unsigned int bridge, const char *suffix, char *key, const size_t key_size)
{
	char prefix[12];

	get_bridge_prefix(bridge, prefix, sizeof(prefix));
	get_prefix_nvram_key(prefix, suffix, key, key_size);
}

/*
 * Reads a bridge-scoped NVRAM value using the lan/lanN naming convention.
 *
 * @param bridge    bridge index; bridge 0 uses the unsuffixed lan namespace
 * @param suffix    NVRAM variable suffix without the separating underscore
 * @param key       scratch buffer receiving the complete NVRAM key
 * @param key_size  size of the key buffer
 * @return          value returned by nvram_safe_get(); never NULL
 */
char *bridge_nvram_get(unsigned int bridge, const char *suffix, char *key, const size_t key_size)
{
	get_bridge_nvram_key(bridge, suffix, key, key_size);
	return nvram_safe_get(key);
}

/*
 * Formats the NVRAM namespace prefix for a WAN unit.
 *
 * @param iWan_unit  WAN unit number; 1 maps to "wan", 2..MWAN_MAX to "wanN"
 * @param sPrefix    destination buffer; must be large enough for "wanN"
 */
void get_wan_prefix(int iWan_unit, char *sPrefix, size_t prefix_size)
{
	if (!sPrefix || !prefix_size)
		return;

	if ((iWan_unit > 1) && (iWan_unit <= MWAN_MAX))
		snprintf(sPrefix, prefix_size, "wan%d", iWan_unit);
	else
		strlcpy(sPrefix, "wan", prefix_size);
}

/*
 * Builds a WAN-scoped NVRAM key.
 *
 * @param wan_unit  WAN unit number
 * @param suffix    NVRAM variable suffix without the separating underscore
 * @param key       destination buffer receiving the complete NVRAM key
 * @param key_size  size of the key buffer
 */
static void get_wan_nvram_key(int wan_unit, const char *suffix, char *key, const size_t key_size)
{
	char prefix[8];

	get_wan_prefix(wan_unit, prefix, sizeof(prefix));
	get_prefix_nvram_key(prefix, suffix, key, key_size);
}

/*
 * Reads a WAN-scoped NVRAM value using the wan/wanN naming convention.
 *
 * @param wan_unit  WAN unit number
 * @param suffix    NVRAM variable suffix without the separating underscore
 * @param key       scratch buffer receiving the complete NVRAM key
 * @param key_size  size of the key buffer
 * @return          value returned by nvram_safe_get(); never NULL
 */
char *wan_nvram_get(int wan_unit, const char *suffix, char *key, const size_t key_size)
{
	get_wan_nvram_key(wan_unit, suffix, key, key_size);
	return nvram_safe_get(key);
}

int get_wan_unit(const char *sPrefix)
{
	char wanstr[8];
	unsigned int i, ret = 1;

	for (i = 1; i <= MWAN_MAX; i++) {
		get_wan_prefix(i, wanstr, sizeof(wanstr));

		if (!strcmp(sPrefix, wanstr)) {
			ret = i;
			break;
		}
	}

	return ret;
}

int get_wan_unit_with_value(const char *suffix, const char *value)
{
	char tmp[64];
	int mwan_num, wan_unit;

	mwan_num = nvram_get_int("mwan_num");
	if ((mwan_num < 1) || (mwan_num > MWAN_MAX))
		mwan_num = 1;

	for (wan_unit = 1; wan_unit <= mwan_num; ++wan_unit) {
		get_wan_prefix(wan_unit, tmp, sizeof(tmp));
		strlcat(tmp, suffix, sizeof(tmp));

		if (nvram_match(tmp, value))
			return wan_unit;
	}

	return -1;
}

int get_wan_proto(void)
{
	return get_wanx_proto("wan");
}

int get_wanx_proto(char *prefix)
{
	char tmp[16];
	const char *names[] = {	/* order must be synced with def at shared.h */
		"static",
		"dhcp",
		"l2tp",
		"pppoe",
		"pptp",
		"ppp3g",
		"lte",
		NULL
	};
	int i;
	const char *p;

	p = prefix_nvram_get(prefix, "proto", tmp, sizeof(tmp));
	for (i = 0; names[i] != NULL; ++i) {
		if (strcmp(p, names[i]) == 0)
			return i + 1;
	}

	return WP_DISABLED;
}

#ifdef TCONFIG_IPV6
int get_ipv6_service(void)
{
	const char *names[] = {	/* order must be synced with def at shared.h */
		"native",	/* IPV6_NATIVE */
		"native-pd",	/* IPV6_NATIVE_DHCP */
		"6to4",		/* IPV6_ANYCAST_6TO4 */
		"sit",		/* IPV6_6IN4 */
		"other",	/* IPV6_MANUAL */
		"6rd",		/* IPV6_6RD */
		"6rd-pd",	/* IPV6_6RD_DHCP */
		NULL
	};
	int i;
	const char *p;

	p = nvram_safe_get("ipv6_service");
	for (i = 0; names[i] != NULL; ++i) {
		if (strcmp(p, names[i]) == 0)
			return i + 1;
	}

	return IPV6_DISABLED;
}

const char *ipv6_router_address(struct in6_addr *in6addr)
{
	char *p;
	struct in6_addr addr;
	static char addr6[INET6_ADDRSTRLEN];

	addr6[0] = '\0';

	if ((p = nvram_get("ipv6_rtr_addr")) && *p) {
		inet_pton(AF_INET6, p, &addr);
	}
	else if ((p = nvram_get("ipv6_prefix")) && *p) {
		inet_pton(AF_INET6, p, &addr);
		addr.s6_addr16[7] = htons(0x0001);
	}
	else {
		return addr6;
	}

	inet_ntop(AF_INET6, &addr, addr6, sizeof(addr6));
	if (in6addr)
		memcpy(in6addr, &addr, sizeof(addr));

	return addr6;
}

/* trim useless 0 from IPv6 address */
const char *ipv6_address(const char *ipaddr6)
{
	struct in6_addr addr;
	static char addr6[INET6_ADDRSTRLEN];

	addr6[0] = '\0';

	if (inet_pton(AF_INET6, ipaddr6, &addr) > 0)
		inet_ntop(AF_INET6, &addr, addr6, sizeof(addr6));

	return addr6;
}

/* extract prefix from configured IPv6 address */
const char *ipv6_prefix(struct in6_addr *in6addr)
{
	static char prefix[INET6_ADDRSTRLEN];
	struct in6_addr addr;
	int i, r;

	prefix[0] = '\0';
	memset(&addr, 0, sizeof(addr));

	if (inet_pton(AF_INET6, nvram_safe_get("ipv6_rtr_addr"), &addr) > 0) {
		r = nvram_get_int("ipv6_prefix_length") ? : 64;
		for (r = 128 - r, i = 15; r > 0; r -= 8) {
			if (r >= 8) {
				addr.s6_addr[i--] = 0;
			}
			else {
				addr.s6_addr[i--] &= (0xff << r);
			}
		}
		inet_ntop(AF_INET6, &addr, prefix, sizeof(prefix));
	}

	if (in6addr)
		memcpy(in6addr, &addr, sizeof(addr));

	return prefix;
}

int calc_6rd_local_prefix(const struct in6_addr *prefix,
	int prefix_len, int relay_prefix_len,
	const struct in_addr *local_ip,
	struct in6_addr *local_prefix, int *local_prefix_len)
{
	/* the following code is based on ipv6calc's code */
	uint32_t local_ip_bits, j;
	int i;

	if (!prefix || !local_ip || !local_prefix || !local_prefix_len) {
		return 0;
	}

	*local_prefix_len = prefix_len + 32 - relay_prefix_len;
	if (*local_prefix_len > 64) {
		return 0;
	}

	local_ip_bits = ntohl(local_ip->s_addr) << relay_prefix_len;

	for (i = 0; i < 4; i++) {
		local_prefix->s6_addr32[i] = prefix->s6_addr32[i];
	}

	for (j = 0x80000000, i = prefix_len; i < *local_prefix_len; i++, j >>= 1)
	{
		if (local_ip_bits & j)
			local_prefix->s6_addr[i >> 3] |= (0x80 >> (i & 0x7));
	}

	return 1;
}
#endif

int using_dhcpc(char *prefix)
{
	char tmp[16];
	switch (get_wanx_proto(prefix)) {
		case WP_DHCP:
		case WP_LTE:
			return 1;
		case WP_L2TP:
		case WP_PPTP:
		case WP_PPPOE: /* PPPoE with MAN */
			return prefix_nvram_get_int(prefix, "pptp_dhcp", tmp, sizeof(tmp));
	}

	return 0;
}

#ifdef TCONFIG_BCMWL6
int is_psta_client(int unit, int subunit)
{
	char *mode;
	int ret = 0;

	if (unit < 0)
		return ret;

	mode = nvram_safe_get(wl_nvname("mode", unit, subunit));

	if (strcmp(mode, "psta") == 0)
		ret = 1;

	return ret;
}
#endif /* TCONFIG_BCMWL6 */

int wl_client(int unit, int subunit)
{
	char *mode = nvram_safe_get(wl_nvname("mode", unit, subunit));

	return ((strcmp(mode, "sta") == 0) || (strcmp(mode, "wet") == 0)
#ifdef TCONFIG_BCMWL6
		|| (strcmp(mode, "psta") == 0)
#endif /* TCONFIG_BCMWL6 */
		);
}

static int append_ifnames(char *dst, size_t size, const char *src, int add_space)
{
	size_t dst_len, src_len, avail;

	if ((dst == NULL) || (src == NULL) || (size == 0))
		return -1;

	dst_len = strlen(dst);
	if (dst_len >= size)
		return -1;

	src_len = strlen(src);
	avail = size - dst_len - 1;

	/* Do not append a partial interface name/list. */
	if ((src_len > avail) || (add_space && (src_len == avail)))
		return -1;

	strlcat(dst, src, size);
	if (add_space)
		strlcat(dst, " ", size);

	return 0;
}

int foreach_wif(int include_vifs, void *param,
	int (*func)(int idx, int unit, int subunit, void *param))
{
#if !defined(TOMATO64) || defined(TOMATO64_BCM53XX)
	char ifnames[BUF_SIZE_64 * BRIDGE_COUNT] = { 0 }; /* increase size depending on bridge count */
	char name[BUF_SIZE_64], ifname[BUF_SIZE_64], *next = NULL;
	int unit = -1, subunit = -1;
	int i, ret = 0;
#ifdef TOMATO64
	int pass, is_vif;

	/* With b43-next there is no wl interface to find, and probing a missing one is slow: the
	 * kernel runs modprobe for it. Set at boot by bcm53xx_load_b43(), 0 with wl.ko. */
	if (nvram_get_int("wifi_phy_count_expected") > 0)
		return 0;
#endif /* TOMATO64 */

	/* LAN interfaces */
	for (i = 0; i < BRIDGE_COUNT; i++) {
		if (append_ifnames(ifnames, sizeof(ifnames), bridge_nvram_get(i, "ifnames", name, sizeof(name)), 1) < 0)
			goto list_full;
	}

	/* WAN interfaces */
	for (i = 1; i <= MWAN_MAX; i++) {
		snprintf(name, sizeof(name), (i == 1 ? "wan_ifnames" : "wan%d_ifnames"), i);
		if (append_ifnames(ifnames, sizeof(ifnames), nvram_safe_get(name), 1) < 0)
			goto list_full;
	}

	/* WL interfaces */
#ifdef TCONFIG_AC3200
	if (append_ifnames(ifnames, sizeof(ifnames), nvram_safe_get("wl2_ifname"), 1) < 0)
		goto list_full;
	if (append_ifnames(ifnames, sizeof(ifnames), nvram_safe_get("wl2_vifs"), 1) < 0)
		goto list_full;
#endif /* TCONFIG_AC3200 */
	if (append_ifnames(ifnames, sizeof(ifnames), nvram_safe_get("wl_ifname"), 1) < 0)
		goto list_full;
	if (append_ifnames(ifnames, sizeof(ifnames), nvram_safe_get("wl0_ifname"), 1) < 0)
		goto list_full;
	if (append_ifnames(ifnames, sizeof(ifnames), nvram_safe_get("wl0_vifs"), 1) < 0)
		goto list_full;
	if (append_ifnames(ifnames, sizeof(ifnames), nvram_safe_get("wl1_ifname"), 1) < 0)
		goto list_full;
	if (append_ifnames(ifnames, sizeof(ifnames), nvram_safe_get("wl1_vifs"), 0) < 0)
		goto list_full;

	goto list_ready;

list_full:
	logmsg(LOG_WARNING, "%s: interface list exceeds buffer size (%zu bytes)", __FUNCTION__, sizeof(ifnames));

list_ready:

	remove_dups(ifnames, sizeof(ifnames));
	sort_list(ifnames, sizeof(ifnames));

#ifndef TOMATO64
	i = 0;
	memset(name, 0, sizeof(name)); /* reset */
	foreach(name, ifnames, next) {
		if (nvifname_to_osifname(name, ifname, sizeof(ifname)) != 0)
			continue;

		if (wl_probe(ifname) || wl_ioctl(ifname, WLC_GET_INSTANCE, &unit, sizeof(unit)))
			continue;

		/* Convert eth name to wl name */
		if (osifname_to_nvifname(name, ifname, sizeof(ifname)) != 0)
			continue;

		/* Slave intefaces have a '.' in the name */
		if (strchr(ifname, '.') && !include_vifs)
			continue;

		if (get_ifname_unit(ifname, &unit, &subunit) < 0)
			continue;

		ret |= func(i++, unit, subunit, param);
	}
#else /* TOMATO64 */
	i = 0;
	/* report every primary before any vif: the GUI indexes its per-radio arrays by callback index */
	for (pass = 0; pass < (include_vifs ? 2 : 1); pass++) {
		memset(name, 0, sizeof(name)); /* reset */
		foreach(name, ifnames, next) {
			if (nvifname_to_osifname(name, ifname, sizeof(ifname)) != 0)
				continue;

			if (wl_probe(ifname) || wl_ioctl(ifname, WLC_GET_INSTANCE, &unit, sizeof(unit)))
				continue;

			/* Convert eth name to wl name */
			if (osifname_to_nvifname(name, ifname, sizeof(ifname)) != 0)
				continue;

			/* Slave intefaces have a '.' in the name */
			is_vif = (strchr(ifname, '.') != NULL);
			if (is_vif && !include_vifs)
				continue;

			if (is_vif != pass)
				continue;

			if (get_ifname_unit(ifname, &unit, &subunit) < 0)
				continue;

			ret |= func(i++, unit, subunit, param);
		}
	}
#endif /* TOMATO64 */
	return ret;
#else /* TOMATO64 && !TOMATO64_BCM53XX */
	return 0;
#endif /* !TOMATO64 || TOMATO64_BCM53XX */
}

void notice_set(const char *path, const char *format, ...)
{
	char p[64];
	char buf[2048];
	va_list args;

	va_start(args, format);
	vsnprintf(buf, sizeof(buf), format, args);
	va_end(args);

	mkdir("/var/notice", 0755);
	snprintf(p, sizeof(p), "/var/notice/%s", path);
	f_write_string(p, buf, 0, 0);

	if (buf[0])
		logmsg(LOG_INFO, "notice[%s]: %s", path, buf);
}

int wan_led(int mode) /* mode: 0 - OFF, 1 - ON */
{
	int model;

	logmsg(LOG_DEBUG, "*** %s: wan_led: led(LED_WHITE,%s)", __FUNCTION__, (mode ? "ON" : "OFF"));

	/* get router model */
	model = get_model();

	/* check router model according to shared/led.c table, LED WHITE */
	if (
#ifdef TCONFIG_BCMARM
	    (model == MODEL_RTN18U)
	    || (model == MODEL_R7000)
	    || (model == MODEL_EX6200)
	    || (model == MODEL_EX7000)
	    || (model == MODEL_R6400)
	    || (model == MODEL_R6400v2)
	    || (model == MODEL_R6700v1)
	    || (model == MODEL_R6700v3)
	    || (model == MODEL_R6900)
	    || (model == MODEL_XR300)
	    || (model == MODEL_RTAC67U)
	    || (model == MODEL_DSLAC68U)
	    || (model == MODEL_RTAC68U)
	    || (model == MODEL_RTAC68UV3)
	    || (model == MODEL_RTAC66U_B1)
	    || (model == MODEL_RTAC1900P)
	    || (model == MODEL_RTAC56U)
	    || (model == MODEL_DIR868L)
	    || (model == MODEL_F9K1113v2_20X0)
	    || (model == MODEL_F9K1113v2)
	    || (model == MODEL_WS880)
	    || (model == MODEL_R6200v2)
	    || (model == MODEL_R6250)
	    || (model == MODEL_AC1450)
	    || (model == MODEL_R6300v2)
	    || (model == MODEL_EA6350v1)
	    || (model == MODEL_EA6350v2)
	    || (model == MODEL_EA6400)
	    || (model == MODEL_EA6700)
	    || (model == MODEL_EA6900)
	    || (model == MODEL_R1D)
	    || (model == MODEL_WZR1750)
#ifdef TCONFIG_BCM714
	    || (model == MODEL_RTAC3100)
	    || (model == MODEL_RTAC88U)
#endif
#ifdef TCONFIG_AC3200
#ifdef TCONFIG_AC5300
	    || (model == MODEL_RTAC5300)
#endif
	    || (model == MODEL_RTAC3200)
	    || (model == MODEL_R8000)
#endif
#else /* !TCONFIG_BCMARM */
	    (model == MODEL_WRT54G) ||
	    (model == MODEL_WRTSL54GS) ||
	    (model == MODEL_DIR320) ||
	    (model == MODEL_WL1600GL) ||
	    (model == MODEL_WRT310Nv1) ||
	    (model == MODEL_WRT160Nv1) ||
	    (model == MODEL_WNR3500L) ||
#ifdef TCONFIG_RTNPLUS
	    (model == MODEL_WNR3500LV2) ||
#endif /* TCONFIG_RTNPLUS */
	    (model == MODEL_WRT160Nv3) ||
	    (model == MODEL_WRT320N) ||
	    (model == MODEL_WRT610Nv2) ||
	    (model == MODEL_E4200)
#ifdef TCONFIG_BCMWL6
	    || (model == MODEL_WNDR4000) ||
	    (model == MODEL_WNDR3400) ||
	    (model == MODEL_F9K1102) ||
	    (model == MODEL_E900) ||
	    (model == MODEL_E1500) ||
	    (model == MODEL_E1550) ||
	    (model == MODEL_E2500) ||
	    (model == MODEL_E1000v2) ||
	    (model == MODEL_RTN12B1) ||
	    (model == MODEL_RTN12C1) ||
	    (model == MODEL_RTN12HP) ||
	    (model == MODEL_RTN15U) ||
	    (model == MODEL_D1800H) ||
	    (model == MODEL_TDN6) ||
	    (model == MODEL_WNDR4500) ||
	    (model == MODEL_WNDR4500V2) ||
	    (model == MODEL_DIR865L)
#endif /* TCONFIG_BCMWL6 */
#endif /* TCONFIG_BCMARM */
	) {
		led(LED_WHITE, mode);
	}

	return mode;
}

int wan_led_off(char *prefix) /* off WAN LED only if no other WAN active */
{
	char tmp[100];
	char ppplink_file[32];
	char wanstr[8];
	int f, up, proto, mwan_num, i;
	struct ifreq ifr;
	int count = 0; /* initialize with zero */
	FILE *f_tmp;

	mwan_num = nvram_get_int("mwan_num");
	if (mwan_num < 1 || mwan_num > MWAN_MAX)
		mwan_num = 1;

	for (i = 1; i <= mwan_num; i++) {
		get_wan_prefix(i, wanstr, sizeof(wanstr));

		up = 0; /* default is 0 (LED_OFF) */
		if (!strcmp(prefix, wanstr))
			continue; /* only check others */

		logmsg(LOG_DEBUG, "*** %s: check %s aliveness...", __FUNCTION__, wanstr);

		switch (proto = get_wanx_proto(wanstr)) {
			case WP_DISABLED:
				break; /* WAN is disabled - skip */
			case WP_STATIC:
			case WP_DHCP:
			case WP_LTE:
				if (!prefix_nvram_match(wanstr, "ipaddr", "0.0.0.0", tmp, sizeof(tmp))) { /* have IP, assume ON */
					up = 1;
					if (((f = socket(AF_INET, SOCK_DGRAM, 0)) >= 0)) { /* check interface */
						strlcpy(ifr.ifr_name, prefix_nvram_get(wanstr, "iface", tmp, sizeof(tmp)), sizeof(ifr.ifr_name));
						if (ioctl(f, SIOCGIFFLAGS, &ifr) < 0)
							up = 0;
						close(f);
						if ((ifr.ifr_flags & IFF_UP) == 0 || (ifr.ifr_flags & IFF_RUNNING) == 0)
							up = 0;
						if ((proto == WP_STATIC) || (proto == WP_DHCP)) {
							int link = wan_phy_link(wanstr);

							if (link == 0) {
								logmsg(LOG_DEBUG, "*** %s: physical Ethernet link DOWN for %s", __FUNCTION__, wanstr);
								up = 0;
							}
						}
					}
				}
				if (up)
					++count;
				break;
			case WP_L2TP:
			case WP_PPTP:
			case WP_PPPOE:
			case WP_PPP3G:
				f_tmp = NULL;
				snprintf(ppplink_file, sizeof(ppplink_file), "/tmp/ppp/%s_link", wanstr);
				if ((f_tmp = fopen(ppplink_file, "r")) != NULL) { /* have PPP link, assume ON */
					up = 1;
					fclose(f_tmp);
				}
				if (up)
					++count;
				break;
			default:
				break;
		}
	}

	if (count > 0) {
		logmsg(LOG_DEBUG, "*** %s: OUT - %s, active WANs count:%d, stay on", __FUNCTION__, prefix, count);
		return count; /* do not LED OFF */
	}
	else {
		logmsg(LOG_DEBUG, "*** %s: OUT - %s, no other active WANs, turn off led", __FUNCTION__, prefix);
		return wan_led(LED_OFF); /* LED OFF */
	}
}

/* function for rstats, cstats, httpd */
long check_wanup_time(char *prefix)
{
	long wanuptime = 0; /* wanX uptime in seconds */
	struct sysinfo si;
	long uptime;
	char wanuptime_file[64];

	sysinfo(&si); /* get time */
	snprintf(wanuptime_file, sizeof(wanuptime_file), "/var/lib/misc/%s_time", prefix);

	if (f_read(wanuptime_file, &uptime, sizeof(uptime)) == sizeof(uptime)) {
		wanuptime = si.uptime - uptime; /* calculate the difference */
		if (wanuptime < 0) /* something wrong? */
			wanuptime = 0;
	}
	else {
		wanuptime = 0; /* something wrong? f_read()? */
	}

	return wanuptime;
}

/* The physical WAN jack must not depend on the configured WAN VLAN. */
int get_default_wan_phy_port(void)
{
	const char *router_name = nvram_safe_get("t_fix1");
	int i;

#ifndef TCONFIG_BCMARM
	/*
	 * WRT54G/GS/GL boards (0x0467, except WHR-G54S boardrev 0x13)
	 * have their dedicated WAN jack on switch port 4. The VLAN GUI
	 * already uses this boardtype/revision mapping. Do not depend on
	 * t_fix1 here: a missing model-name match would wrongly select
	 * port 0 and shift the port-state and VLAN captions.
	 *
	 * Keep this independent of WAN0 enable state and vlanXports, so
	 * reassigning the WAN jack cannot move the physical display slots.
	 */
	if ((strtoul(nvram_safe_get("boardtype"), NULL, 0) == 0x0467) && (strtoul(nvram_safe_get("boardrev"), NULL, 0) != 0x13))
		return 4;
#endif

#ifdef TCONFIG_BCMARM
	/* ARM routers with WAN on Port 4 */
	/* t_fix1 contains only the model name, not the manufacturer prefix. */
	static const char *port4_routers[] = { "AC1450", "R6200v2", "R6250",
	                                       "R6300v2", "RT-AC56U", "RT-AC56S", "RT-AC3100",
	                                       "RT-AC88U", "DIR868L", "EA6200", "EA6350v1", "EA6350v2",
	                                       "EA6400", "EA6500v2", "EA6700", "R7900", "R8000",
	                                       "WZR-1750DHP", NULL
	                                     };
#else
	/*
	 * MIPS port-4 model names: known and suspected t_fix1 mismatches.
	 *
	 * get_default_wan_phy_port() compares each entry below literally with
	 * nvram_safe_get("t_fix1"). In rc/init.c, t_fix1 is assigned from 'name';
	 * the manufacturer and 'ver' are added separately to t_model_name.
	 * A model name shown in the GUI is therefore not necessarily the
	 * string stored in t_fix1. An unsuccessful match makes this function
	 * return the default physical WAN port (0), even on port-4 routers.
	 *
	 * Confirmed by the current initialization code:
	 * - E1200 v1/v2 are identified as MODEL_E1500/MODEL_E900 and both
	 *   store boot_hw_model ("E1200") in t_fix1. A single table entry
	 *   covers both hardware revisions (issue #71).
	 * - "E2500 v1.0" does not match MODEL_E2500, which assigns
	 *   name = "E2500 v1/v2/v3". The matching entry is also present,
	 *   making "E2500 v1.0" redundant for this code path.
	 *
	 * Mismatches with the usual stock CFE identifiers:
	 * - "E900 v1.0" and "E3200 v1.0": their MODEL_* cases read 'name'
	 *   from boot_hw_model and 'ver' from boot_hw_ver independently.
	 *   If boot_hw_model is "E900" or "E3200", respectively, and
	 *   boot_hw_ver is "1.0", t_fix1 has no version suffix and these
	 *   table entries cannot match. Verify the actual NVRAM values.
	 *
	 * Needs router-specific verification before changing the table:
	 * - "E1500 v1.0", "E1550 v1.0": likewise use boot_hw_model for
	 *   'name', so the suffix may only be part of t_model_name.
	 * - "E800 v1.0": no dedicated MODEL_E800 initialization case exists.
	 *   Check the MODEL_E900 alias, CFE values and physical mapping.
	 *
	 * Do not rename or remove entries based only on this source review:
	 * actual hardware revisions, bootloader values and switch-port wiring
	 * must be confirmed first. When a port-order issue is reported, collect
	 * the following on the affected router:
	 *
	 *   nvram get t_fix1
	 *   nvram get boot_hw_model
	 *   nvram get boot_hw_ver
	 *   nvram get vlan1ports
	 *   nvram get vlan2ports
	 *   robocfg show
	 *
	 * Compare the values with rc/init.c and the physical port layout,
	 * then update the table in a separate, hardware-validated fix.
	 * Other unverified entries are intentionally left unchanged.
	 */
	/* MIPS routers with WAN on Port 4 */
	static const char *port4_routers[] = { "RT-N10P", "RT-N12 A1", "RT-N12 B1", "RT-N12 C1", "RT-N12 D1",
	                                       "RT-N12 HP", "RT-N15U", "RT-N53", "RT-N53 A1",
	                                       "Share Max N300 (F7D3301/F7D7301) v1",
	                                       "Play Max / N600 HD (F7D4301/F7D8301) v1", "WNDR3400",
	                                       "WNDR3400v2", "WNDR3400v3", "R6300 V1",
	                                       "Share N300 (F7D3302/F7D7302) v1",
	                                       "Play N600 (F7D4302/F7D8302) v1", "N600 DB Wireless N+",
	                                       "Dir-620 C1", "E800 v1.0", "E900 v1.0", "E1200",
	                                       "E1500 v1.0", "E1550 v1.0", "E2500 v1.0",
	                                       "E2500 v1/v2/v3", "E3200 v1.0", "E4200 v1", "WNDR3700v3",
	                                       "WNDR4000", "WNDR4500 V1", "WNDR4500 V2", NULL
	                                     };
#endif

	for (i = 0; port4_routers[i]; ++i) {
		if (strcmp(router_name, port4_routers[i]) == 0)
			return 4;
	}

	return 0;
}

int get_wan_phy_port(char *prefix)
{
	char ifname[IFNAMSIZ], ports_var[32], ports_buf[128], tmp[128];
	char *token, *last_token = NULL, *saveptr = NULL;
	int vport = 0, vport_last = 0;

	strlcpy(ifname, prefix_nvram_get(prefix, "ifname", tmp, sizeof(tmp)), sizeof(ifname));
	if (!*ifname || (strcmp(ifname, "none") == 0))
		return -1;

	if (snprintf(ports_var, sizeof(ports_var), "%sports", ifname) >= (int)sizeof(ports_var))
		return -1;

	strlcpy(ports_buf, nvram_safe_get(ports_var), sizeof(ports_buf));
	token = strtok_r(ports_buf, " \t", &saveptr);

	if (token) {
		while (*token && !isdigit((unsigned char)*token))
			token++;
		if (*token)
			vport = atoi(token);
		else
			token = NULL;

		last_token = token;
		while ((token = strtok_r(NULL, " \t", &saveptr)) != NULL)
			last_token = token;

		if (last_token) {
			while (*last_token && !isdigit((unsigned char)*last_token))
				last_token++;
			if (*last_token)
				vport_last = atoi(last_token);
		}
	}

	/*
	 * A secondary WAN has no model-specific dedicated-port fallback.
	 * A single vlanXports entry is therefore already an explicit mapping
	 * (for example "1") and must not be rejected merely because there is
	 * no CPU-port token in that NVRAM value.
	 */
	if (strcmp(prefix, "wan") != 0)
		return last_token ? vport : -1;

	/*
	 * Preserve the primary-WAN fallback for incomplete switch mappings.
	 * This remains independent of the GUI's physical port ordering.
	 */
	if (!last_token || (vport_last == vport) || (vport_last == 0))
		return get_default_wan_phy_port();

	return vport;
}


/*
 * Return the physical Ethernet link state for a WAN switch port.
 *
 *  1 = link up
 *  0 = link down
 * -1 = state cannot be determined
 *
 * Broadcom VLAN netdevs stay IFF_RUNNING while the external switch port is
 * unplugged, so SIOCGIFFLAGS alone cannot detect a modem/cable link loss.
 */
int wan_phy_link(char *prefix)
{
#ifndef TOMATO64
	char line[128], state[16], tmp[32];
	int port, wan_port;
	FILE *f;
#else
	struct ifreq ifr;
	char tmp[32];
	char *ifname;
	int s, r;
#endif /* TOMATO64 */

	/* Wireless-client WANs have no physical switch carrier to monitor. */
	if (*prefix_nvram_get(prefix, "sta", tmp, sizeof(tmp)))
		return -1;

#ifndef TOMATO64
	wan_port = get_wan_phy_port(prefix);
	if (wan_port < 0)
		return -1;

	if ((f = popen("/usr/sbin/robocfg showports 2>/dev/null", "r")) == NULL)
		return -1;

	while (fgets(line, sizeof(line), f)) {
		if (sscanf(line, "Port %d: %15s", &port, state) != 2)
			continue;
		if (port != wan_port)
			continue;

		pclose(f);
		return (strncmp(state, "DOWN", 4) == 0) ? 0 : 1;
	}

	pclose(f);
	return -1;
#else
	/* IFF_RUNNING tracks the WAN netdev's carrier; SIOCGIFFLAGS is lockless,
	 * unlike sysfs carrier, which spins while RTNL is held */
	ifname = prefix_nvram_get(prefix, "ifname", tmp, sizeof(tmp));
	if (!*ifname || (strcmp(ifname, "none") == 0) || (strlen(ifname) >= sizeof(ifr.ifr_name)))
		return -1;

	if ((s = socket(AF_INET, SOCK_DGRAM, 0)) < 0)
		return -1;

	memset(&ifr, 0, sizeof(ifr));
	strlcpy(ifr.ifr_name, ifname, sizeof(ifr.ifr_name));
	r = ioctl(s, SIOCGIFFLAGS, &ifr);
	close(s);

	if ((r < 0) || ((ifr.ifr_flags & IFF_UP) == 0))
		return -1;

	return (ifr.ifr_flags & IFF_RUNNING) ? 1 : 0;
#endif /* TOMATO64 */
}


int check_wanup(char *prefix)
{
	FILE *f;
	int up = 0;
	int proto;
	char buf1[64];
	char buf2[64];
	const char *name;
	int s;
	struct ifreq ifr;
	char tmp[100];
	char ppplink_file[64];
	char pppd_name[16];

	proto = get_wanx_proto(prefix);

	if (proto == WP_DISABLED) {
		return 0;
	}

	if ((proto == WP_PPTP) || (proto == WP_L2TP) || (proto == WP_PPPOE) || (proto == WP_PPP3G)) {
		snprintf(ppplink_file, sizeof(ppplink_file), "/tmp/ppp/%s_link", prefix);

		if (f_read_string(ppplink_file, buf1, sizeof(buf1)) > 0) {
			/* contains the base name of a file in /var/run/ containing pid of a daemon */
			snprintf(buf2, sizeof(buf2), "/var/run/%s.pid", buf1);

			if (f_read_string(buf2, buf1, sizeof(buf1)) > 0) {
				name = psname(atoi(buf1), buf2, sizeof(buf2));

				if (proto == WP_L2TP)
					strlcpy(pppd_name, "pppd", sizeof(pppd_name));
				else
					snprintf(pppd_name, sizeof(pppd_name), "pppd%s", prefix);

				logmsg(LOG_DEBUG, "*** %s: %s pppd name=%s, psname=%s", __FUNCTION__, (proto == WP_L2TP ? "L2TP" : ""), pppd_name, name);

				if (strcmp(name, pppd_name) == 0)
					up = 1;
			}
			else {
				logmsg(LOG_DEBUG, "*** %s: error reading %s", __FUNCTION__, buf2);
			}
			if (!up) {
				unlink(ppplink_file); /* stale PPP connection fix, also used in wan_led_off */
				logmsg(LOG_DEBUG, "*** %s: required daemon not found, assuming link is dead", __FUNCTION__);
			}
		}
		else {
			logmsg(LOG_DEBUG, "*** %s: error reading %s", __FUNCTION__, ppplink_file);
		}
	}
	else if (!prefix_nvram_match(prefix, "ipaddr", "0.0.0.0", tmp, sizeof(tmp))) {
		logmsg(LOG_DEBUG, "*** %s: %s have IP, assume ON", __FUNCTION__, prefix);
		up = 1;
	}
	else {
		logmsg(LOG_DEBUG, "*** %s: default !up", __FUNCTION__);
		goto state; /* don't turn off WAN LED */
	}

	if ((up) && ((s = socket(AF_INET, SOCK_DGRAM, 0)) >= 0)) {
		strlcpy(ifr.ifr_name, prefix_nvram_get(prefix, "iface", tmp, sizeof(tmp)), sizeof(ifr.ifr_name));

		if (ioctl(s, SIOCGIFFLAGS, &ifr) < 0) {
			up = 0;
			logmsg(LOG_DEBUG, "*** %s: SIOCGIFFLAGS", __FUNCTION__);
		}
		close(s);

		if (((ifr.ifr_flags & IFF_UP) == 0) || ((ifr.ifr_flags & IFF_RUNNING) == 0)) {
			up = 0;
			logmsg(LOG_DEBUG, "*** %s: !IFF_UP || !IFF_RUNNING", __FUNCTION__);
		}

		if ((proto == WP_STATIC) || (proto == WP_DHCP)) {
			int link = wan_phy_link(prefix);

			if (link == 0) {
				logmsg(LOG_DEBUG, "*** %s: physical Ethernet link DOWN for %s", __FUNCTION__, prefix);
				up = 0;
			}
		}
	}

state:
	if (up) { /* also check result from mwwatchdog */
		if ((nvram_get_int("mwan_cktime") == 0) || prefix_nvram_get_int(prefix, "ck_pause", buf1, sizeof(buf1))) /* skip checking on this WAN */
			return up;

		snprintf(buf1, sizeof(buf1), "/var/lib/misc/%s_state", prefix);
		if ((f = fopen(buf1, "r")) == NULL) /* no state file? so probably wan is just up */
			return up;

		fscanf(f, "%d", &up);
		fclose(f);
	}
	logmsg(LOG_DEBUG, "*** %s: state of %s is %d", __FUNCTION__, prefix, up);
	return up;
}

#ifdef TCONFIG_DNSCRYPT
int dnscrypt_cache_ready(void)
{
	struct stat st;

	if (!mkdir(DNSCRYPT_DIR, 0700))
		return 1;

	return !lstat(DNSCRYPT_DIR, &st) && S_ISDIR(st.st_mode) && st.st_uid == geteuid() && !(st.st_mode & 0077);
}

const char *dnscrypt_list_path(void)
{
	if (f_exists(DNSCRYPT_LIST_ALT))
		return DNSCRYPT_LIST_ALT;

	return f_exists(DNSCRYPT_LIST_CACHE) && dnscrypt_cache_ready() ? DNSCRYPT_LIST_CACHE : "/etc/dnscrypt-resolvers.csv";
}

/* name<address<provider<public key<DNSSEC<no logs */
static int dnscrypt_parse(const char *name, const char *data, dnscrypt_saved_t *s)
{
	char *p, *id;
	size_t i, n;

	if (!str_isalnum_extra(name, "._-", 1, 40) || strlcpy(s->data, data, sizeof(s->data)) >= sizeof(s->data))
		return 0;

	p = s->data;
	id = strsep(&p, "<");
	s->address = strsep(&p, "<");
	s->provider = strsep(&p, "<");
	s->key = strsep(&p, "<");
	s->dnssec = strsep(&p, "<");
	s->nolog = strsep(&p, "<");
	if (!s->nolog || p || strcmp(id, name) ||
	    !*s->address || strlen(s->address) > 53 || s->address[strspn(s->address, "0123456789abcdefABCDEF.:[]")] ||
	    !str_isalnum_extra(s->provider, "._-", 1, 253) ||
	    (strcmp(s->dnssec, "yes") && strcmp(s->dnssec, "no")) ||
	    (strcmp(s->nolog, "yes") && strcmp(s->nolog, "no")))
		return 0;

	n = strlen(s->key);
	if (n != 64 && n != 79)
		return 0;
	for (i = 0; i < n; ++i) {
		if (n == 79 && i % 5 == 4) {
			if (s->key[i] != ':')
				return 0;
		}
		else if (!isxdigit((unsigned char)s->key[i]))
			return 0;
	}
	return 1;
}

int dnscrypt_saved(const char *name, dnscrypt_saved_t *s)
{
	return dnscrypt_parse(name, nvram_safe_get("dnscrypt_resolver_data"), s);
}

/* Resolve the submitted name locally. Never accept a key from the form.
 * An unrelated Save after reboot must not restore an older ROM key */
int dnscrypt_snapshot(const char *name, char *out)
{
	dnscrypt_saved_t saved;
	char line[512], *col[14], *p;
	FILE *fp;
	int i, n, ok;

	*out = 0;
	if (f_exists(DNSCRYPT_LIST_ALT) || (nvram_match("dnscrypt_resolver", name) && dnscrypt_saved(name, &saved)))
		return 1;

	if (!(fp = fopen(dnscrypt_list_path(), "r")))
		return 0;

	ok = 0;
	if (fgets(line, sizeof(line), fp)) {
		while (fgets(line, sizeof(line), fp)) {
			p = line;
			for (i = 0; i < 14 && p; ++i)
				col[i] = strsep(&p, ",");
			if (i != 14 || p || strcmp(col[0], name))
				continue;

			n = snprintf(out, DNSCRYPT_DATA_SIZE, "%s<%s<%s<%s<%s<%s", name, col[10], col[11], col[12], col[7], col[8]);
			ok = n > 0 && n < DNSCRYPT_DATA_SIZE && dnscrypt_parse(name, out, &saved);
			break;
		}
	}
	fclose(fp);

	return ok;
}
#endif /* TCONFIG_DNSCRYPT */

/* DNS backend priority: DNSCrypt, Stubby, ctrld; do not change NVRAM */
int dns_backend_active(void)
{
#ifdef TCONFIG_DNSCRYPT
	if (nvram_get_int("dnscrypt_proxy"))
		return DNS_BACKEND_DNSCRYPT;
#endif
#ifdef TCONFIG_STUBBY
	if (nvram_get_int("stubby_proxy"))
		return DNS_BACKEND_STUBBY;
#endif
#ifdef TCONFIG_CTRLD
	if (nvram_get_int("ctrld_proxy"))
		return DNS_BACKEND_CTRLD;
#endif
	return DNS_BACKEND_NONE;
}

int dns_backend_no_resolv(void)
{
	switch (dns_backend_active()) {
#ifdef TCONFIG_DNSCRYPT
	case DNS_BACKEND_DNSCRYPT:
		return nvram_match("dnscrypt_priority", "2");
#endif
#ifdef TCONFIG_STUBBY
	case DNS_BACKEND_STUBBY:
		return nvram_match("stubby_priority", "2");
#endif
#ifdef TCONFIG_CTRLD
	case DNS_BACKEND_CTRLD:
		return nvram_match("ctrld_priority", "2");
#endif
	default:
		return 0;
	}
}

const dns_list_t *get_dns(char *prefix)
{
	static dns_list_t dns;
	char s[512];
	int n;
	int i, j;
	struct in_addr ia;
	char d[7][22];
	unsigned short port;
	char *c;
	char tmp[100];

	dns.count = 0;

	if (prefix_nvram_get_int(prefix, "dns_auto", tmp, sizeof(tmp)))
		snprintf(s, sizeof(s), " %s", prefix_nvram_get(prefix, "get_dns", tmp, sizeof(tmp)));
	else {
		strlcpy(s, prefix_nvram_get(prefix, "dns", tmp, sizeof(tmp)), sizeof(s));
		if (prefix_nvram_get_int(prefix, "addget", tmp, sizeof(tmp)) && !dns_backend_no_resolv()) {
			/* add received DNS servers to the static DNS server list */
			logmsg(LOG_DEBUG, "*** %s: adding received servers (%s) to the static DNS server list", __FUNCTION__, prefix_nvram_get(prefix, "get_dns", tmp, sizeof(tmp)));
			snprintf(s + strlen(s), sizeof(s) - strlen(s), " %s", prefix_nvram_get(prefix, "get_dns", tmp, sizeof(tmp)));
		}
	}

	n = sscanf(s, "%21s %21s %21s %21s %21s %21s %21s", d[0], d[1], d[2], d[3], d[4], d[5], d[6]);
	for (i = 0; i < n; ++i) {
		port = 53;

		if ((c = strchr(d[i], ':')) != NULL) {
			*c++ = 0;
			if (((j = atoi(c)) < 1) || (j > 0xFFFF))
				continue;

			port = j;
		}

		if (inet_pton(AF_INET, d[i], &ia) > 0) {
			for (j = dns.count - 1; j >= 0; --j) {
				if ((dns.dns[j].addr.s_addr == ia.s_addr) && (dns.dns[j].port == port))
					break;
			}
			if (j < 0) {
				dns.dns[dns.count].port = port;
				dns.dns[dns.count++].addr.s_addr = ia.s_addr;
				if (dns.count == 6)
					break;
			}
		}
	}

	return &dns;
}

void set_action(int a)
{
	int r = 3;
	while (f_write("/var/lock/action", &a, sizeof(a), 0, 0) != sizeof(a)) {
		sleep(1);
		if (--r == 0)
			return;
	}
	if (a != ACT_IDLE)
		sleep(2);
}

int check_action(void)
{
	int a;
	int r = 3;

	while (f_read("/var/lock/action", &a, sizeof(a)) != sizeof(a)) {
		sleep(1);
		if (--r == 0)
			return ACT_UNKNOWN;
	}

	return a;
}

int wait_action_idle(int n)
{
	while (n-- > 0) {
		if (check_action() == ACT_IDLE)
			return 1;
		sleep(1);
	}

	return 0;
}

const wanface_list_t *get_wanfaces(char *prefix)
{
	static wanface_list_t wanfaces;
	char *ip, *iface;
	int proto;
	char tmp[32];

	wanfaces.count = 0;

	proto = get_wanx_proto(prefix);

	if ((proto == WP_PPTP) || (proto == WP_L2TP) ||
	    ((proto == WP_PPPOE) && using_dhcpc(prefix))) {
		while (wanfaces.count < 2) {
			if (wanfaces.count == 0) {
				ip = prefix_nvram_get(prefix, "ppp_get_ip", tmp, sizeof(tmp));
				iface = prefix_nvram_get(prefix, "iface", tmp, sizeof(tmp));
				if (!(*iface))
					iface = "ppp+";
			}
			else {
				ip = prefix_nvram_get(prefix, "ipaddr", tmp, sizeof(tmp));
				if (!(*ip) || strcmp(ip, "0.0.0.0") == 0)
					iface = "";
				else
					iface = prefix_nvram_get(prefix, "ifname", tmp, sizeof(tmp));
			}

			strlcpy(wanfaces.iface[wanfaces.count].ip, ip, sizeof(wanfaces.iface[0].ip));
			strlcpy(wanfaces.iface[wanfaces.count].name, iface, IFNAMSIZ);
			++wanfaces.count;
		}
	}
	else {
		ip = (proto == WP_DISABLED) ? "0.0.0.0" : prefix_nvram_get(prefix, "ipaddr", tmp, sizeof(tmp));

		if ((proto == WP_PPPOE) || (proto == WP_PPP3G)) {
			iface = prefix_nvram_get(prefix, "iface", tmp, sizeof(tmp));
			if (!(*iface))
				iface = "ppp+";
		}
		else
			iface = prefix_nvram_get(prefix, "ifname", tmp, sizeof(tmp));

		strlcpy(wanfaces.iface[wanfaces.count].ip, ip, sizeof(wanfaces.iface[0].ip));
		strlcpy(wanfaces.iface[wanfaces.count++].name, iface, IFNAMSIZ);
	}

	return &wanfaces;
}

const char *get_wanface(char *prefix)
{
	return (*get_wanfaces(prefix)).iface[0].name;
}

#ifdef TCONFIG_IPV6
const char *get_wan6face(void)
{
	switch (get_ipv6_service()) {
		case IPV6_NATIVE:
		case IPV6_NATIVE_DHCP:
			return get_wanface("wan");
		case IPV6_ANYCAST_6TO4:
			return "v6to4";
		case IPV6_6IN4:
			return "v6in4";
		case IPV6_6RD:
			return "6rd";
		case IPV6_6RD_DHCP:
			return "6rd-pd";
	}

	return nvram_safe_get("ipv6_ifname");
}
#endif

const char *get_wanip(char *prefix)
{
	if (!check_wanup(prefix))
		return "0.0.0.0";

	return (*get_wanfaces(prefix)).iface[0].ip;
}

const char *getifaddr(char *ifname, int family, int linklocal)
{
	static char buf[INET6_ADDRSTRLEN];
	void *addr = NULL;
	struct ifaddrs *ifap, *ifa;

	if (getifaddrs(&ifap) != 0) {
		logmsg(LOG_DEBUG, "*** %s: getifaddrs failed: %s", __FUNCTION__, strerror(errno));
		return NULL;
	}

	for (ifa = ifap; ifa; ifa = ifa->ifa_next) {
		if ((ifa->ifa_addr == NULL) ||
		    (strncmp(ifa->ifa_name, ifname, IFNAMSIZ) != 0) ||
		    (ifa->ifa_addr->sa_family != family))
			continue;

#ifdef TCONFIG_IPV6
		if (ifa->ifa_addr->sa_family == AF_INET6) {
			struct sockaddr_in6 *s6 = (struct sockaddr_in6 *)(ifa->ifa_addr);
			if (IN6_IS_ADDR_LINKLOCAL(&s6->sin6_addr) ^ linklocal)
				continue;
			addr = (void *)&(s6->sin6_addr);
		}
		else
#endif
		{
			struct sockaddr_in *s = (struct sockaddr_in *)(ifa->ifa_addr);
			addr = (void *)&(s->sin_addr);
		}

		if ((addr) && inet_ntop(ifa->ifa_addr->sa_family, addr, buf, sizeof(buf)) != NULL) {
			freeifaddrs(ifap);
			return buf;
		}
	}

	freeifaddrs(ifap);

	return NULL;
}

int is_intf_up(const char* ifname)
{
	struct ifreq ifr;
	int sfd;
	int ret = 0;

	if (!((sfd = socket(AF_INET, SOCK_RAW, IPPROTO_RAW)) < 0)) {
		strlcpy(ifr.ifr_name, ifname, sizeof(ifr.ifr_name));
		if (!ioctl(sfd, SIOCGIFFLAGS, &ifr) && (ifr.ifr_flags & IFF_UP))
			ret = 1;

		close(sfd);
	}

	return ret;
}

long get_uptime(void)
{
	struct sysinfo si;
	sysinfo(&si);

	return si.uptime;
}

char *wl_nvname(const char *nv, int unit, int subunit)
{
	static char tmp[128];
	char prefix[] = "wlXXXXXXXXXX_";

	if (unit < 0)
		strlcpy(prefix, "wl_", sizeof(prefix));
	else if (subunit > 0)
		snprintf(prefix, sizeof(prefix), "wl%d.%d_", unit, subunit);
	else
		snprintf(prefix, sizeof(prefix), "wl%d_", unit);

	return strlcat_r(prefix, nv, tmp, sizeof(tmp));
}

int get_radio(int unit)
{
	uint32 n;

	return (wl_ioctl(nvram_safe_get(wl_nvname("ifname", unit, 0)), WLC_GET_RADIO, &n, sizeof(n)) == 0) &&
		((n & WL_RADIO_SW_DISABLE)  == 0);
}

void set_radio(int on, int unit)
{
	uint32 n;

#ifndef WL_BSS_INFO_VERSION
#error WL_BSS_INFO_VERSION
#endif

#if WL_BSS_INFO_VERSION >= 108
	n = on ? (WL_RADIO_SW_DISABLE << 16) : ((WL_RADIO_SW_DISABLE << 16) | 1);
	wl_ioctl(nvram_safe_get(wl_nvname("ifname", unit, 0)), WLC_SET_RADIO, &n, sizeof(n));
	if (!on) {
		if (unit == 0)
			led(LED_WLAN, LED_OFF);
#ifdef TCONFIG_RTNPLUS /* RT-N+ */
		if (unit == 1)
			led(LED_5G, LED_OFF);
#ifdef TCONFIG_AC3200
		if (unit == 2)
			led(LED_52G, LED_OFF);
#endif /* TCONFIG_AC3200 */
#endif /* TCONFIG_RTNPLUS */
	}
	else {
		if (unit == 0)
			led(LED_WLAN, LED_ON);
#ifdef TCONFIG_RTNPLUS /* RT-N+ */
		if (unit == 1)
			led(LED_5G, LED_ON);
#ifdef TCONFIG_AC3200
		if (unit == 2)
			led(LED_52G, LED_ON);
#endif /* TCONFIG_AC3200 */
#endif /* TCONFIG_RTNPLUS */
	}
#else /* WL_BSS_INFO_VERSION >= 108 */
	n = on ? 0 : WL_RADIO_SW_DISABLE;
	wl_ioctl(nvram_safe_get(wl_nvname("ifname", unit, 0)), WLC_SET_RADIO, &n, sizeof(n));
	if (!on) {
		led(LED_WLAN, LED_OFF);
	}
	else {
		led(LED_WLAN, LED_ON);
	}
#endif /* WL_BSS_INFO_VERSION >= 108 */
}

int mtd_getinfo(const char *mtdname, int *part, int *size)
{
	FILE *f;
	char s[256];
	char t[256];
	int r;

	r = 0;
	if ((strlen(mtdname) < 128) && (strcmp(mtdname, "pmon") != 0)) {
		snprintf(t, sizeof(t), "\"%s\"", mtdname);
		if ((f = fopen("/proc/mtd", "r")) != NULL) {
			while (fgets(s, sizeof(s), f) != NULL) {
				if ((sscanf(s, "mtd%d: %x", part, size) == 2) && (strstr(s, t) != NULL)) {
					/* don't accidentally mess with bl (0) */
					if (*part > 0)
						r = 1;
					break;
				}
			}
			fclose(f);
		}
	}
	if (!r) {
		*size = 0;
		*part = -1;
	}
	return r;
}

int nvram_get_int(const char *key)
{
	return atoi(nvram_safe_get(key));
}

/*
long nvram_xget_long(const char *name, long min, long max, long def)
{
	const char *p;
	char *e;
	long n;

	p = nvram_get(name);
	if ((p != NULL) && (*p != 0)) {
		n = strtol(p, &e, 0);
		if ((e != p) && ((*e == 0) || (*e == ' ')) && (n > min) && (n < max)) {
			return n;
		}
	}
	return def;
}
*/

int nvram_get_file(const char *key, const char *fname, int max)
{
	int n;
	char *p;
	unsigned char *b;
	unsigned int decoded_max;
	size_t input_len;
	int r;

	if (max < 0)
		return 0;

	r = 0;
	p = nvram_safe_get(key);
	input_len = strlen(p);
	if ((input_len > (size_t)max) || (input_len > INT_MAX))
		return 0;

	n = (int)input_len;
	decoded_max = base64_decoded_len(n);
	if ((decoded_max == 0) && (n != 0))
		return 0;

	if ((b = malloc(decoded_max ? (size_t)decoded_max : 1)) != NULL) {
		n = base64_decode(p, b, n);
		if ((n > 0) && ((unsigned int)n <= decoded_max))
			r = (f_write(fname, b, n, 0, 0644) == n);
		free(b);
	}
	return r;
/*
	char b[2048];
	int n;
	char *p;

	p = nvram_safe_get(key);
	n = strlen(p);
	if (n <= max) {
		n = base64_decode(p, b, n);
		if (n > 0) return (f_write(fname, b, n, 0, 0700) == n);
	}
	return 0;
*/
}

int nvram_set_file(const char *key, const char *fname, int max)
{
	char *in;
	char *out;
	unsigned long file_len;
	unsigned int encoded_max;
	int n;
	int r;

	if (max < 0)
		return 0;

	file_len = f_size(fname);
	if ((file_len == (unsigned long)-1) || (file_len > (unsigned long)max))
		return 0;

	max = (int)file_len;
	encoded_max = base64_encoded_len(max);
	if ((encoded_max == 0) && (max != 0))
		return 0;

	r = 0;
	if (f_read_alloc(fname, &in, max) == max) {
		if ((out = malloc((size_t)encoded_max + 1)) != NULL) {
			n = base64_encode((unsigned char *)in, out, max);
			if ((n >= 0) && ((unsigned int)n <= encoded_max)) {
				out[n] = '\0';
				nvram_set(key, out);
				r = 1;
			}
			free(out);
		}
		free(in);
	}
	return r;
/*
	char a[2048];
	char b[4096];
	int n;

	if (((n = f_read(fname, &a, sizeof(a))) > 0) && (n <= max)) {
		n = base64_encode(a, b, n);
		b[n] = 0;
		nvram_set(key, b);
		return 1;
	}
	return 0;
*/
}

int nvram_contains_word(const char *key, const char *word)
{
	return (find_word(nvram_safe_get(key), word) != NULL);
}

int nvram_is_empty(const char *key)
{
	char *p;

	return (((p = nvram_get(key)) == NULL) || (*p == 0));
}

void nvram_commit_x(void)
{
	if (!nvram_get_int("debug_nocommit"))
		nvram_commit();
}

char *getNVRAMVar(const char *text, const int unit)
{
	char buffer[256];
	snprintf(buffer, sizeof(buffer), text, unit);

	return nvram_safe_get(buffer);
}

void chld_reap(int sig)
{
	while (waitpid(-1, NULL, WNOHANG) > 0) {}
}

int gen_urandom(char *buf1, unsigned char *buf2, size_t buf_sz, const unsigned int addtid)
{
	unsigned long long sn;

	if (!buf_sz || (!buf1 && !buf2))
		return 0;

	if (buf1) {
		if (f_read("/dev/urandom", &sn, sizeof(sn)) != (int)sizeof(sn)) {
			buf1[0] = '\0';
			return 0;
		}

		if (addtid)
			snprintf(buf1, buf_sz, "TID%llx", sn);
		else
			snprintf(buf1, buf_sz, "%llu", sn & 0x7FFFFFFFFFFFFFFFULL);
	}
	else {
		if ((buf_sz > INT_MAX) || (f_read("/dev/urandom", buf2, (int)buf_sz) != (int)buf_sz)) {
			memset(buf2, 0, buf_sz);
			return 0;
		}
	}

	return 1;
}
