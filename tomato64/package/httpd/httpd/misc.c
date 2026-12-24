/*
 *
 * Tomato Firmware
 * Copyright (C) 2006-2009 Jonathan Zarate
 *
 * Fixes/updates (C) 2018 - 2026 pedro
 * https://freshtomato.org/
 *
 */


#include "tomato.h"

#include <ctype.h>
#include <sys/sysinfo.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <net/if.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/types.h>
#include <dirent.h>
#include <time.h>
#include <sys/statfs.h>
#include <netdb.h>
#include <net/route.h>

#ifdef TCONFIG_IPV6
 #include <ifaddrs.h>
#endif

#include <wlioctl.h>
#include <wlutils.h>

#define NOT_AVAIL	"--"

typedef struct {
	unsigned long total;
	unsigned long free;
	unsigned long buffers;
	unsigned long cached;
	unsigned long swaptotal;
	unsigned long swapfree;
	unsigned long maxfreeram;
	unsigned long slabrecl;
} meminfo_t;

#ifdef TOMATO64
typedef struct {
	double total;
	double free;
} diskinfo_t;
#endif /* TOMATO64 */


int is_ascii_alnum(unsigned char c)
{
	return (c >= 'A' && c <= 'Z') ||
	       (c >= 'a' && c <= 'z') ||
	       (c >= '0' && c <= '9');
}

/* to javascript-safe string */
char *js_string(const char *s)
{
	static const char hex[] = "0123456789abcdef";
	unsigned char c;
	char *buffer;
	char *b;
	size_t len;

	if (!s)
		return NULL;

	len = strlen(s);
	if (len > ((size_t)-1 - 1) / 4)
		return NULL;

	if ((buffer = malloc((len * 4) + 1)) != NULL) {
		b = buffer;
		while ((c = *s++) != 0) {
			if ((c == '<') || (c == '"') || (c == '\'') || (c == '\\') || (!isprint(c))) {
				*b++ = '\\';
				*b++ = 'x';
				*b++ = hex[c >> 4];
				*b++ = hex[c & 0x0f];
			}
			else
				*b++ = c;
		}
		*b = 0;
	}

	return buffer;
}

/* to html-safe string */
char *html_string(const char *s)
{
	unsigned char c;
	char *buffer;
	char *b;
	size_t len;

	if (!s)
		return NULL;

	len = strlen(s);
	if (len > ((size_t)-1 - 1) / 6)
		return NULL;

	if ((buffer = malloc((len * 6) + 1)) != NULL) {
		b = buffer;
		while ((c = *s++) != 0) {
			if ((c == '&') || (c == '<') || (c == '>') || (c == '"') || (c == '\'') || (!isprint(c))) {
				int n = snprintf(b, 7, "&#%u;", (unsigned int)c);

				if ((n < 0) || (n >= 7)) {
					free(buffer);
					return NULL;
				}
				b += n;
			}
			else
				*b++ = c;
		}
		*b = 0;
	}

	return buffer;
}

/* removes \r */
char *unix_string(const char *s)
{
	char *buffer;
	char *b;
	char c;

	if ((buffer = malloc(strlen(s) + 1)) != NULL) {
		b = buffer;
		while ((c = *s++) != 0) {
			if (c != '\r')
				*b++ = c;
		}
		*b = 0;
	}

	return buffer;
}

/* # days, ##:##:## */
char *reltime(time_t t, char *buf, const size_t buf_sz)
{
	int days;
	int m;

	if (t < 0)
		t = 0;

	days = t / 86400;
	m = t / 60;

	memset(buf, 0, buf_sz); /* reset */

	if (days > 0) /* show days if they are NOT equal to zero */
		snprintf(buf, buf_sz, "%d day%s, ", days, ((days == 1) ? "" : "s"));

	snprintf(buf + strlen(buf), buf_sz - strlen(buf), "%02d%s %02d%s %02d%s", ((m / 60) % 24), "h", (m % 60), "m", (int)(t % 60), "s");

	return buf;
}

int get_client_info(char *mac, char *ifname)
{
	FILE *f;
	char s[256];
#ifdef TCONFIG_IPV6
	char ip[INET6_ADDRSTRLEN];
#else
	char ip[INET_ADDRSTRLEN];
#endif

/*
# ip neigh show fe80:0:0::201:02ff:fe03:0405
fe80::201:2ff:fe3:405 dev br0 lladdr 00:01:02:03:04:05 REACHABLE
*/
	if (clientsai.ss_family == AF_INET) {
		inet_ntop(clientsai.ss_family, &(((struct sockaddr_in*)&clientsai)->sin_addr), ip, sizeof(ip));
		snprintf(s, sizeof(s), "ip neigh show %s", ip);
	}
#ifdef TCONFIG_IPV6
	else if (clientsai.ss_family == AF_INET6) {
		inet_ntop(clientsai.ss_family, &(((struct sockaddr_in6*)&clientsai)->sin6_addr), ip, sizeof(ip));
		if (IN6_IS_ADDR_V4MAPPED(&(((struct sockaddr_in6*)&clientsai)->sin6_addr)))
			snprintf(s, sizeof(s), "ip neigh show %s", ip + 7); /* chop off the ::ffff: to get the ipv4 bit */
		else
			snprintf(s, sizeof(s), "ip neigh show %s", ip);
	}
#endif

	if ((f = popen(s, "r"))) {
		while (fgets(s, sizeof(s), f)) {
			if (sscanf(s, "%*s dev %16s lladdr %17s %*s", ifname, mac) == 2) {
				pclose(f);
				return 1;
			}
		}
		pclose(f);
	}

	return 0;
}

/* <% lanip(mode); %>
 * <mode>
 * 1	return first 3 octets (192.168.1)
 * 2	return last octet (1)
 * else	return full (192.168.1.1)
 *
 * =>	for all active bridges
 */
void asp_lanip(int argc, char **argv)
{
	char *nv, *p;
	char s[64];
	char mode;
	char comma = ' ';
	int br;

	mode = argc ? *argv[0] : 0;

	web_puts("\nvar lanip = [");
	for (br = 0; br < BRIDGE_COUNT; br++) {
		get_bridge_nvram_key(br, "ipaddr", s, sizeof(s));
		if ((nv = nvram_get(s)) != NULL) {
			memset(s, 0, sizeof(s));
			snprintf(s, sizeof(s), "%s", nv);
			if ((p = strrchr(s, '.')) != NULL) {
				*p = 0;
				web_printf("%c'%s'", comma, ((mode == '1') ? s : (mode == '2') ? (p + 1) : nv));
				comma = ',';
			}
		}
	}
	web_puts("];\n");
}

/*	<% psup(process); %>
 *	returns 1 if process is running
 */
void asp_psup(int argc, char **argv)
{
	const char isup[] = "isup.";
	const char c[] = "=parseInt('";
	const char e[] = "');\n";
#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
	int i;
	char buf[16];
#endif

	if (argc != 1)
		return;

	/* special case: print all */
	if (strcmp(argv[0], "all") == 0) {
		/* always */
		web_printf("\n%sdropbear%s%d%s", isup, c, pidof("dropbear") > 0, e);
		web_printf("%stelnetd%s%d%s", isup, c, pidof("telnetd") > 0, e);
#ifdef TCONFIG_UPNP
		web_printf("%sminiupnpd%s%d%s", isup, c, pidof("miniupnpd") > 0, e);
#endif /* TCONFIG_UPNP */
		web_printf("%sdnsmasq%s%d%s", isup, c, pidof("dnsmasq") > 0, e);
		web_printf("%sqos%s%d%s", isup, c, qos_status(), e);
		web_printf("%sbwl%s%d%s", isup, c, bwlimit_status(), e);
#ifdef TCONFIG_NGINX
		web_printf("%snginx%s%d%s", isup, c, pidof("nginx") > 0, e);
		web_printf("%smysqld%s%d%s", isup, c, pidof("mysqld") > 0, e);
#endif
#ifdef TCONFIG_MEDIA_SERVER
		web_printf("%sminidlna%s%d%s", isup, c, pidof("minidlna") > 0, e);
#endif
#ifdef TCONFIG_TINC
		web_printf("%stincd%s%d%s", isup, c, pidof("tincd") > 0, e);
#endif
#ifdef TCONFIG_BBT
		web_printf("%stransmission%s%d%s", isup, c, pidof("transmission-da") > 0, e);
#endif
#ifdef TCONFIG_SAMBASRV
		web_printf("%ssamba%s%d%s", isup, c, pidof("smbd") > 0, e);
#endif
#ifdef TCONFIG_FTP
		web_printf("%sftpd%s%d%s", isup, c, pidof("vsftpd") > 0, e);
#endif
#ifdef TCONFIG_TOR
		web_printf("%stor%s%d%s", isup, c, pidof("tor") > 0, e);
#endif
#ifdef TCONFIG_PPTPD
		web_printf("%spptpclient%s%d%s", isup, c, pidof("pptpclient") > 0, e);
		web_printf("%spptpd%s%d%s", isup, c, pidof("pptpd") > 0, e);
#endif
#ifdef TCONFIG_OPENVPN
		for (i = 1; i <= OVPN_CLIENT_COUNT; i++) {
			snprintf(buf, sizeof(buf), "vpnclient%d", i);
			web_printf("%s%s%s%d%s", isup, buf, c, pidof(buf) > 0, e);
		}
		for (i = 1; i <= OVPN_SERVER_COUNT; i++) {
			snprintf(buf, sizeof(buf), "vpnserver%d", i);
			web_printf("%s%s%s%d%s", isup, buf, c, pidof(buf) > 0, e);
		}
#endif
#ifdef TCONFIG_WIREGUARD
		for (i = 0; i < WG_INTERFACE_COUNT; i++) {
			snprintf(buf, sizeof(buf), "wg%d", i);
			web_printf("%swireguard%d%s%d%s", isup, i, c, wg_status(buf), e);
		}
#endif
	}
	else
		web_printf("%d", pidof(argv[0]) > 0);
}

static int get_memory(meminfo_t *m)
{
	FILE *f;
	char s[128];
	int ok = 0;

	memset(m, 0, sizeof(*m));
	if ((f = fopen("/proc/meminfo", "r"))) {
		while (fgets(s, sizeof(s), f)) {
			if (strncmp(s, "MemTotal:", 9) == 0) {
				m->total = strtoul(s + 12, NULL, 10) * 1024;
				++ok;
			}
#ifndef TOMATO64
			else if (strncmp(s, "MemFree:", 8) == 0) {
				m->free = strtoul(s + 12, NULL, 10) * 1024;
#else
			else if (strncmp(s, "MemAvailable:", 13) == 0) {
				m->free = strtoul(s + 16, NULL, 10) * 1024;
#endif /* TOMATO64 */
				++ok;
			}
			else if (strncmp(s, "Buffers:", 8) == 0) {
				m->buffers = strtoul(s + 12, NULL, 10) * 1024;
				++ok;
			}
			else if (strncmp(s, "Cached:", 7) == 0) {
				m->cached = strtoul(s + 12, NULL, 10) * 1024;
				++ok;
			}
			else if (strncmp(s, "SwapTotal:", 10) == 0) {
				m->swaptotal = strtoul(s + 12, NULL, 10) * 1024;
				++ok;
			}
			else if (strncmp(s, "SwapFree:", 9) == 0) {
				m->swapfree = strtoul(s + 11, NULL, 10) * 1024;
				++ok;
			}
			else if (strncmp(s, "SReclaimable:", 13) == 0) {
				m->slabrecl = strtoul(s + 15, NULL, 10) * 1024;
				++ok;
			}
		}
		fclose(f);
	}
	if (ok == 0)
		return 0;

	m->maxfreeram = m->free;
#ifndef TOMATO64
	if (nvram_match("t_cafree", "1"))
		m->maxfreeram += (m->cached + m->buffers + m->slabrecl);
#endif /* TOMATO64 */

	return 1;
}

#ifdef TOMATO64
static int get_disk(diskinfo_t *d)
{

	struct statvfs fs_info;
	const char *path = "/"; // Root partition

	memset(d, 0, sizeof(*d));

	// Get filesystem stats for the root partition
	if (statvfs(path, &fs_info) == -1) {
		return 1;
	}

	// Calculate sizes in bytes
	unsigned long long block_size = fs_info.f_frsize; // Fundamental filesystem block size
	unsigned long long total_blocks = fs_info.f_blocks; // Total blocks
	unsigned long long free_blocks = fs_info.f_bfree; // Free blocks for all users

	d->total = (double)(total_blocks * block_size);
	d->free  = (double)(free_blocks * block_size);

	return 0;
}
#endif /* TOMATO64 */

#ifndef TOMATO64
static char* get_cfeversion(char *buf, const size_t buf_sz)
{
	FILE *f;
	char s[16] = "";
	int len = 0;
	char *netgear = nvram_get("board_id"); /* U12HXXXXXX_NETGEAR for FT mips and arm */
	char *cfe_version = nvram_get("cfe_version"); /* Ex.: Netgear R7000 cfe_version=v1.0.22 ; for FT mips and arm */
	char *bl_version = nvram_get("bl_version"); /* Ex.: Asus RT-N18U bl_version=2.0.0.9 ; for FT mips and arm */

	memset(buf, 0, buf_sz);

	/* check nvram first to speed up */
	/* Asus */
	if (bl_version != NULL) {
		len = strlen(bl_version);
		strlcpy(s, bl_version, sizeof(s));
	}
	/* Netgear */
	else if (cfe_version != NULL) {
		len = strlen(cfe_version);
		strlcpy(s, cfe_version, sizeof(s));
	}
	else {
		/* get ASUS Bootloader version */
		if ((netgear == NULL) && ((f = popen("strings /dev/mtd0ro | grep bl_version | cut -d '=' -f2", "r")))) {
			if (fgets(s, 15, f) != NULL)
				len = strlen(s);

			pclose(f);
		}

		if (len == 0 && netgear != NULL && !strncmp(netgear, "U12H", 4)) { /* check for netgear router to speed up here! */
			/* get NETGEAR CFE version */
			if ((f = popen("strings /dev/mtd1ro | grep cfe_version | cut -d '=' -f2", "r"))) {
				if (fgets(s, 15, f) != NULL)
					len = strlen(s);

				pclose(f);
			}
		}
	}

	if (len == 0)
		strlcpy(buf, NOT_AVAIL, buf_sz);
	else {
		strlcpy(buf, s, buf_sz);
		buf[strcspn(buf, "\n")] = 0;
	}

	return buf;
}
#endif /* TOMATO64 */

#ifdef TCONFIG_IPV6
static void print_ipv6_infos(void) /* show IPv6 DUID and addresses: wan, dns, lan, lan-ll, lan1, lan1-ll, lan2, lan2-ll, lan3, lan3-ll */
{
	char buffer[INET6_ADDRSTRLEN];
	char buffer2[16];
	const char *p_tmp;
	char *dns = NULL;
	char *next = NULL;
	struct in6_addr addr;
	int cnt = 0;
	char br;
	FILE *fp = NULL;
	char line[TOMATO_DUID_MAX_LEN];

	if (!ipv6_enabled())
		return;

	/* DUID */
	if ((fp = fopen(TOMATO_DUID_GUI, "r"))) {
		fgets(line, sizeof(line), fp);
		web_printf("\tip6_duid: '%s',\n", line);
		fclose(fp);
	}
	else
		web_printf("\tip6_duid: '%s',\n", NOT_AVAIL);

	/* check LAN */
	for (br = 0; br < BRIDGE_COUNT; br++) {
		char bridge[12];
		get_bridge_suffix(br, bridge, sizeof(bridge));

		if (*bridge_nvram_get(br, "ipaddr", buffer2, sizeof(buffer2))) {
			/* check LANx IPv6 address and copy to buffer */
			p_tmp = NULL;
			p_tmp = getifaddr(bridge_nvram_get(br, "ifname", buffer2, sizeof(buffer2)), AF_INET6, 0); /* global address */
			if (p_tmp != NULL) {
				memset(buffer, 0, sizeof(buffer));
				snprintf(buffer, sizeof(buffer), "%s", p_tmp);
				web_printf("\tip6_lan%s: '%s',\n", bridge, buffer);
			}
			/* check LAN IPv6 link local address and copy to buffer */
			p_tmp = NULL;
			p_tmp = getifaddr(bridge_nvram_get(br, "ifname", buffer2, sizeof(buffer2)), AF_INET6, 1); /* link local address */
			if (p_tmp != NULL) {
				memset(buffer, 0, sizeof(buffer));
				snprintf(buffer, sizeof(buffer), "%s", p_tmp);
				web_printf("\tip6_lan%s_ll: '%s',\n", bridge, buffer);
			}
		}
	}

	/* check WAN */
	if (strcmp(get_wan6face(),"") != 0) {
		/* check WAN IPv6 address and copy to buffer */
		p_tmp = NULL;
		p_tmp = getifaddr((char *) get_wan6face(), AF_INET6, 0); /* global address */
		if (p_tmp != NULL) {
			memset(buffer, 0, sizeof(buffer));
			snprintf(buffer, sizeof(buffer), "%s", p_tmp);
			web_printf("\tip6_wan: '%s',\n", buffer);
		}
	}

	/* Check static DNS first; use learned DNS only when no static address is valid. */
	for (br = 0; (br < 2) && (cnt == 0); br++) {
		dns = nvram_safe_get(br ? "ipv6_get_dns" : "ipv6_dns");

		memset(buffer, 0, sizeof(buffer));
		foreach(buffer, dns, next) {
			if ((cnt < 2) && (inet_pton(AF_INET6, buffer, &addr) == 1)) {
				cnt++;
				web_printf("\tip6_wan_dns%d: '%s',\n", cnt, buffer);
			}
		}
	}
	memset(buffer, 0, sizeof(buffer)); /* reset */
	p_tmp = NULL;
	next = NULL;
}

void asp_calc6rdlocalprefix(int argc, char **argv)
{
	struct in6_addr prefix_addr, local_prefix_addr;
	int prefix_len = 0, relay_prefix_len = 0, local_prefix_len = 0;
	struct in_addr wanip_addr;
	char local_prefix[INET6_ADDRSTRLEN];
	char s[128];
	char prefix[] = "wan";

	if (argc != 3)
		return;

	inet_pton(AF_INET6, argv[0], &prefix_addr);
	prefix_len = atoi(argv[1]);
	relay_prefix_len = atoi(argv[2]);
	inet_pton(AF_INET, get_wanip(prefix), &wanip_addr);

	if (calc_6rd_local_prefix(&prefix_addr, prefix_len, relay_prefix_len, &wanip_addr, &local_prefix_addr, &local_prefix_len)
	    && inet_ntop(AF_INET6, &local_prefix_addr, local_prefix, sizeof(local_prefix)) != NULL) {
		snprintf(s, sizeof(s), "\nlocal_prefix = '%s/%d';\n", local_prefix, local_prefix_len);
		web_puts(s);
	}
}
#endif

static int get_flashsize()
{
/*
# cat /proc/mtd
dev:    size   erasesize  name
mtd0: 00020000 00010000 "pmon"
mtd1: 007d0000 00010000 "linux"
*/
	FILE *f;
	char s[512];
	unsigned int size;
	char partname[17];
#ifndef TCONFIG_NAND
	int found = 0;
#endif

	if ((f = fopen("/proc/mtd", "r"))) {
		while (fgets(s, sizeof(s), f)) {
			if (sscanf(s, "%*s %X %*s %16s", &size, partname) != 2)
				continue;

			if (strcmp(partname, "\"linux\"") == 0) {
#ifndef TCONFIG_NAND
				found = 1;
#endif
				break;
			}
		}
		fclose(f);
	}

#ifdef TCONFIG_NAND
	return 128; /* little trick for now - FIXIT */
#else
	if (found) {
		if ((size > 0x2000000) && (size < 0x4000000))
			return 64;
		else if ((size > 0x1000000) && (size < 0x2000000))
			return 32;
		else if ((size > 0x800000) && (size < 0x1000000))
			return 16;
		else if ((size > 0x400000) && (size < 0x800000))
			return 8;
		else if ((size > 0x200000) && (size < 0x400000))
			return 4;
		else if ((size > 0x100000) && (size < 0x200000))
			return 2;
		else
			return 1;
	}
	else
		return 0;
#endif
}

#if 0
void asp_jiffies(int argc, char **argv)
{
	char sa[128];
	FILE *a;
	char *e = NULL;
	char *f = NULL;
	const char procstat[] = "/proc/stat";

	if ((a = fopen(procstat, "r"))) {
		fgets(sa, sizeof(sa), a);

		e = sa;

		if ((e = strchr(sa, ' ')) != NULL)
			e = e + 2;
		if ((f = strchr(sa, 10)) != NULL)
			*f = 0;

		web_printf("\njiffies = ['%s'];\n", e);

		fclose(a);
	}
}
#endif /* 0 */

void asp_etherstates(int argc, char **argv)
{
#ifndef TOMATO64
	FILE *f;
	char line[128], state[32], router_name[64], wan_state[16];
	char prefix[16], tmp_nv[32], wan_labels[MAX_PORT_ID + 1][64];
	char *tmp;
	int vport, port_num, port_count, mwan_num, wan_unit, wan_port, display_port;
	int proto, wan_map_complete;
	int i, j;
	static const char ports_disabled[] = "\netherstates = {port0: 'disabled'};\netherwans = null;\n";
	/* port state storage */
	typedef struct {
		int port_num;
		char state[16];
	} port_state_t;

	port_state_t ports[16];
	port_state_t temp;

	/* initialize variables */
	vport = get_default_wan_phy_port();
	port_count = 0;
	wan_map_complete = 1;
	memset(wan_state, 0, sizeof(wan_state));
	memset(wan_labels, 0, sizeof(wan_labels));

	if (!nvram_match("lan_state", "1")) {
		web_puts(ports_disabled);
		return;
	}

	/* get router name */
	tmp = nvram_safe_get("t_fix1");
	memset(router_name, 0, sizeof(router_name));
	strlcpy(router_name, tmp, sizeof(router_name));


	/* execute robocfg and parse output */
	if (!(f = popen("robocfg showports 2>/dev/null", "r"))) {
		web_puts(ports_disabled);
		return;
	}

	/* read and parse robocfg output */
	while (fgets(line, sizeof(line), f)) {
		if (strstr(line, "Port ") == line) {
			if (sscanf(line, "Port %d: %s", &port_num, state) == 2) {
				/* skip management ports 7 and 8 */
				if ((port_num == 7) || (port_num == 8))
					continue;
#ifndef TCONFIG_EXTSW
				/* skip port 5 if no extended switch */
				if (port_num == 5)
					continue;
#endif
				/* store WAN port state separately */
				if (port_num == vport) {
					strlcpy(wan_state, state, sizeof(wan_state));
					continue;
				}
#ifdef TCONFIG_BCMARM
				/* skip specific ports for special routers */
				if (strcmp(router_name, "MiWiFi") == 0) {
					if ((port_num == 1) || (port_num == 3))
						continue;
				}
				if (strcmp(router_name, "AC15") == 0) {
					if (port_num == 1)
						continue;
				}
#endif
				/* store LAN port */
				if (port_count < 16) {
					ports[port_count].port_num = port_num;
					strlcpy(ports[port_count].state, state, sizeof(ports[port_count].state));
					port_count++;
				}
			}
		}
	}
	pclose(f);

	/* check if we need to invert port order */
	if (nvram_get_int("lan_invert") == 1) {
#ifdef TCONFIG_EXTSW
		/* for extended switch: sort ports 0-3 in reverse, then add port 5 */

		/* bubble sort in reverse order (only for ports 0-3) */
		for (i = 0; i < port_count - 1; i++) {
			for (j = 0; j < port_count - i - 1; j++) {
				if (ports[j].port_num < 5 && ports[j + 1].port_num < 5) {
					if (ports[j].port_num < ports[j + 1].port_num) {
						temp = ports[j];
						ports[j] = ports[j + 1];
						ports[j + 1] = temp;
					}
				}
			}
		}
		/* move port 5 to end if present */
		for (i = 0; i < port_count; i++) {
			if (ports[i].port_num == 5) {
				temp = ports[i];

				for (j = i; j < port_count - 1; j++) {
					ports[j] = ports[j + 1];
				}
				ports[port_count-1] = temp;
				break;
			}
		}
#else
		/* simple reverse sort for non-extended switch */
		for (i = 0; i < port_count - 1; i++) {
			for (j = 0; j < port_count - i - 1; j++) {
				if (ports[j].port_num < ports[j + 1].port_num) {
					temp = ports[j];
					ports[j] = ports[j + 1];
					ports[j + 1] = temp;
				}
			}
		}
#endif
	}

	/* output the result */
	web_puts("\netherstates = {");

	/* WAN port is always Port 0 in output */
	web_printf("port0: '%s'", wan_state[0] ? wan_state : "DOWN");

	/* output LAN ports as Port 1, 2, 3, ... */
	j = 1;
	for (i = 0; i < port_count; i++) {
		web_printf(",port%d: '%s'", j, ports[i].state);
		j++;
	}

	web_puts("};\n");

	/*
	 * Map wired WANs onto fixed physical display slots, independent of
	 * WAN0 and VLAN reassignment. An empty object means no wired WAN is
	 * active; null means an active wired WAN could not be mapped.
	 */
	mwan_num = nvram_get_int("mwan_num");
	if ((mwan_num < 1) || (mwan_num > MWAN_MAX))
		mwan_num = 1;

	for (wan_unit = 1; wan_unit <= mwan_num; ++wan_unit) {
		get_wan_prefix(wan_unit, prefix, sizeof(prefix));
		proto = get_wanx_proto(prefix);

		if ((proto == WP_DISABLED) || (proto == WP_LTE) || (proto == WP_PPP3G))
			continue;

		/* A wireless-client WAN has no physical Ethernet switch port. */
		if (*prefix_nvram_get(prefix, "sta", tmp_nv, sizeof(tmp_nv)))
			continue;

		wan_port = get_wan_phy_port(prefix);
		if (wan_port < 0) {
			wan_map_complete = 0;
			break;
		}

		display_port = -1;
		if (wan_port == vport)
			display_port = 0;
		else {
			for (i = 0; i < port_count; ++i) {
				if (ports[i].port_num == wan_port) {
					display_port = i + 1;
					break;
				}
			}
		}

		if ((display_port < 0) || (display_port > MAX_PORT_ID)) {
			wan_map_complete = 0;
			break;
		}

		if (wan_labels[display_port][0] != '\0')
			strlcat(wan_labels[display_port], "/", sizeof(wan_labels[display_port]));

		snprintf(line, sizeof(line), "WAN%d", wan_unit - 1);
		strlcat(wan_labels[display_port], line, sizeof(wan_labels[display_port]));
	}

	if (!wan_map_complete) {
		web_puts("etherwans = null;\n");
		return;
	}

	web_puts("etherwans = {");
	j = 0;
	for (i = 0; i <= MAX_PORT_ID; ++i) {
		if (wan_labels[i][0] == '\0')
			continue;

		web_printf("%sport%d: '%s'", j ? "," : "", i, wan_labels[i]);
		j++;
	}
	web_puts("};\n");
#else /* TOMATO64 */
	char path[64];
	char buf[32];
	char speed[16], duplex[4];
	int port;
	unsigned n;

	if (!nvram_match("lan_state", "1")) {
		web_puts("\netherstates = {port0: 'disabled'};\n");
		return;
	}

	web_puts("\netherstates = {");
	n = 0;

	for (port = 0; port <= MAX_PORT_ID; port++) {
		snprintf(path, sizeof(path), "/sys/class/net/eth%d", port);

		/* skip non-existent interfaces */
		if (access(path, F_OK) != 0)
			continue;

		/* check link state */
		snprintf(path, sizeof(path), "/sys/class/net/eth%d/carrier", port);
		if (f_read_string(path, buf, sizeof(buf)) <= 0 || atoi(buf) != 1) {
			web_printf("%sport%d: 'DOWN'", n ? "," : "", port);
			n++;
			continue;
		}

		/* read speed */
		speed[0] = '\0';
		snprintf(path, sizeof(path), "/sys/class/net/eth%d/speed", port);
		if (f_read_string(path, buf, sizeof(buf)) > 0) {
			int spd = atoi(buf);
			if (spd > 0)
				snprintf(speed, sizeof(speed), "%d", spd);
		}

		/* read duplex */
		duplex[0] = '\0';
		snprintf(path, sizeof(path), "/sys/class/net/eth%d/duplex", port);
		if (f_read_string(path, buf, sizeof(buf)) > 0) {
			if (buf[0] == 'f' || buf[0] == 'F')
				strlcpy(duplex, "FD", sizeof(duplex));
			else if (buf[0] == 'h' || buf[0] == 'H')
				strlcpy(duplex, "HD", sizeof(duplex));
		}

		if (speed[0] && duplex[0])
			web_printf("%sport%d: '%s%s'", n ? "," : "", port, speed, duplex);
		else
			/* carrier is up but speed/duplex unknown (bridge or virtual NIC) */
			web_printf("%sport%d: 'Unknown!'", n ? "," : "", port);

		n++;
	}

	web_puts("};\n");
#endif /* TOMATO64 */
}

void asp_anonupdate(int argc, char **argv)
{
	FILE *f;
	char s[32], *a, b[16];
	unsigned n;

	if (nvram_match("tomatoanon_notify", "1")) {
		web_puts("\nanonupdate = {");

		n = 0;
		if ((f = fopen("/tmp/anon.version", "r"))) {
			while (fgets(s, sizeof(s), f)) {
				if (sscanf(s, "have_update=%s", b) == 1)
					a = "update";
				else
					continue;

				web_printf("%s%s: '%s'", n ? "," : "", a, b);
				n++;
			}
			fclose(f);
		}
		web_puts("};\n");
	}
	else
		web_puts("\nanonupdate = {update: 'no'};\n");
}

void asp_sysinfo(int argc, char **argv)
{
	struct sysinfo si;
	char s[64];
	meminfo_t mem;

#ifdef TOMATO64
	diskinfo_t disk;
	char cpu_model[64];
#endif /* TOMATO64 */
	char system_type[64];
#ifndef TOMATO64
	char cpuclk[32];
#else
	char cpuclk[32] = "";
#endif /* TOMATO64 */
#ifndef TOMATO64
	char cfe_version[16];
#endif /* TOMATO64 */
#ifdef TCONFIG_RTNPLUS /* RT-N+ */
	char wl_tempsense[256];
#endif

#ifdef TCONFIG_BCMARM
#ifndef TOMATO64
	char cputemp[8];
#else
	char cputemp[8] = "";
#endif /* TOMATO64 */
	char sa[128];
	FILE *a;
	char *e = NULL;
	char *f = NULL;
	const char procstat[] = "/proc/stat";

	get_cpuinfo(system_type, sizeof(system_type), cpuclk, sizeof(cpuclk), cputemp, sizeof(cputemp));
#else
	get_cpuinfo(system_type, sizeof(system_type), cpuclk, sizeof(cpuclk));
#endif

#ifdef TOMATO64
	get_cpumodel(cpu_model, sizeof(cpu_model));
	get_disk(&disk);
#endif /* TOMATO64 */


#ifdef TCONFIG_RTNPLUS /* RT-N+ */
	get_wl_tempsense(wl_tempsense, sizeof(wl_tempsense));
#endif

#ifndef TOMATO64
	get_cfeversion(cfe_version, sizeof(cfe_version));
#endif /* TOMATO64 */

	web_puts("\nsysinfo = {\n");

#ifdef TCONFIG_IPV6
	print_ipv6_infos();
#endif
	sysinfo(&si);
	get_memory(&mem);
	web_printf("\tuptime: %ld,\n"
	           "\tuptime_s: '%s',\n"
	           "\tloads: [%ld, %ld, %ld],\n"
	           "\ttotalram: %lu,\n"
	           "\tfreeram: %lu,\n"
	           "\tbufferram: %lu,\n"
	           "\tcached: %lu,\n"
	           "\ttotalswap: %lu,\n"
	           "\tfreeswap: %lu,\n"
	           "\ttotalfreeram: %lu,\n"
	           "\tprocs: %d,\n"
	           "\tflashsize: %d,\n"
	           "\tsystemtype: '%s',\n"
	           "\tcpuclk: '%s',\n"
#ifdef TCONFIG_BCMARM
	           "\tcputemp: '%s',\n"
#endif
#ifdef TCONFIG_RTNPLUS /* RT-N+ */
	           "\twlsense: '%s',\n"
#endif
#ifdef TOMATO64
	           "\tcpumodel: '%s',\n"
	           "\tcpucount: '%d',\n"
	           "\tniccount: '%d',\n"
	           "\tdisktotal: '%.0f',\n"
	           "\tdiskfree: '%.0f'",
#endif /* TOMATO64 */
#ifndef TOMATO64
	           "\tcfeversion: '%s'",
#endif /* TOMATO64 */
	           si.uptime,
	           reltime(si.uptime, s, sizeof(s)),
	           si.loads[0], si.loads[1], si.loads[2],
	           mem.total, mem.free,
	           mem.buffers, mem.cached,
	           mem.swaptotal, mem.swapfree,
	           mem.maxfreeram,
	           si.procs,
	           get_flashsize(),
	           system_type,
	           cpuclk,
#ifdef TCONFIG_BCMARM
	           cputemp,
#endif
#ifdef TCONFIG_RTNPLUS /* RT-N+ */
	           wl_tempsense,
#endif
#ifdef TOMATO64
	           cpu_model,
	           get_nprocs(),
	           nvram_get_int("nics"),
		   disk.total,
		   disk.free);
#endif /* TOMATO64 */
#ifndef TOMATO64
	           cfe_version);
#endif /* TOMATO64 */

#ifdef TCONFIG_BCMARM
	if ((a = fopen(procstat, "r"))) {
		fgets(sa, sizeof(sa), a);
		e = sa;
		if ((e = strchr(sa, ' ')) != NULL)
			e = e + 2;
		if ((f = strchr(sa, 10)) != NULL)
			*f = 0;

		web_printf(",\n\tjiffies: '%s'\n", e);

		fclose(a);
	}
	else
		web_puts("\n");
#endif

	web_puts("};\n");
}

void asp_activeroutes(int argc, char **argv)
{
	FILE *f;
	struct in_addr ia;
	char s[512], dev[17], s_dest[16], s_gateway[16], s_mask[16];
	unsigned long dest, gateway, flags, mask;
	unsigned metric;
	int n;

	web_puts("\nactiveroutes = [");
	n = 0;
	if ((f = fopen("/proc/net/route", "r"))) {
		while (fgets(s, sizeof(s), f)) {
			if (sscanf(s, "%16s%lx%lx%lx%*s%*s%u%lx", dev, &dest, &gateway, &flags, &metric, &mask) != 6)
				continue;
			if ((flags & RTF_UP) == 0)
				continue;

			if (dest != 0) {
				ia.s_addr = dest;
				strlcpy(s_dest, inet_ntoa(ia), sizeof(s_dest));
			}
			else
				strlcpy(s_dest, "default", sizeof(s_dest));

			if (gateway != 0) {
				ia.s_addr = gateway;
				strlcpy(s_gateway, inet_ntoa(ia), sizeof(s_gateway));
			}
			else
				strlcpy(s_gateway, "*", sizeof(s_gateway));

			ia.s_addr = mask;
			strlcpy(s_mask, inet_ntoa(ia), sizeof(s_mask));
			web_printf("%s['%s','%s','%s','%s',%u]", n ? "," : "", dev, s_dest, s_gateway, s_mask, metric);
			++n;
		}
		fclose(f);
	}

#ifdef TCONFIG_IPV6
	int pxlen, i;
	char addr6x[80];
	struct sockaddr_in6 snaddr6;
	char addr6[40], nhop6[40];

	if ((ipv6_enabled()) && ((f = fopen("/proc/net/ipv6_route", "r")))) {
		while (fgets(s, sizeof(s), f)) {
			if (sscanf(s, "%32s%x%*s%*s%32s%x%*s%*s%lx%s\n", addr6x + 14, &pxlen, addr6x + 40 + 7, &metric, &flags, dev) != 6)
				continue;

			if ((flags & RTF_UP) == 0)
				continue;

			i = 0;
			char *p = addr6x + 14;
			do {
				if (!*p) {
					if (i == 40) { /* nul terminator for 1st address? */
						addr6x[39] = 0; /* Fixup... need 0 instead of ':' */
						++p; /* skip and continue */
						continue;
					}
					goto OUT;
				}
				addr6x[i++] = *p++;
				if (!((i + 1) % 5))
					addr6x[i++] = ':';
			} while (i < 40 + 28 + 7);

			inet_pton(AF_INET6, addr6x, (struct sockaddr *) &snaddr6.sin6_addr);
			if (IN6_IS_ADDR_UNSPECIFIED(&snaddr6.sin6_addr))
				strlcpy(addr6, "default", sizeof(addr6));
			else
				inet_ntop(AF_INET6, &snaddr6.sin6_addr, addr6, sizeof(addr6));

			inet_pton(AF_INET6, addr6x + 40, (struct sockaddr *) &snaddr6.sin6_addr);
			if (IN6_IS_ADDR_UNSPECIFIED(&snaddr6.sin6_addr))
				strlcpy(nhop6, "*", sizeof(nhop6));
			else
				inet_ntop(AF_INET6, &snaddr6.sin6_addr, nhop6, sizeof(nhop6));

			web_printf("%s['%s','%s','%s','%d',%u]", n ? "," : "", dev, addr6, nhop6, pxlen, metric);
			++n;
		}
OUT:
		fclose(f);
	}
#endif

	web_puts("];\n");
}

void asp_cgi_get(int argc, char **argv)
{
	char *v;
	int i;

	for (i = 0; i < argc; ++i) {
		v = js_string(webcgi_get(argv[i]));
		if (v) {
			web_puts(v);
			free(v);
		}
	}
}

void asp_time(int argc, char **argv)
{
	time_t t;
	char s[64];

	t = time(NULL);
	if (t < Y2K)
		web_puts("<span class=\"blinking\">Not Available</span>");
	else {
		strftime(s, sizeof(s), "%a, %d %b %Y %H:%M:%S %z", localtime(&t));
		web_puts(s);
	}
}

void asp_ntp(int argc, char **argv)
{
	web_putfile("/tmp/ntpd", WOF_JAVASCRIPT);
}

#ifdef TCONFIG_SDHC
void asp_mmcid(int argc, char **argv)
{
	FILE *f;
	char s[32], *a, b[16];
	unsigned n, size;

	web_puts("\nmmcid = {");
	n = 0;
	if ((f = fopen("/proc/mmc/status", "r"))) {
		while (fgets(s, sizeof(s), f)) {
			size = 1;
			if (sscanf(s, "Card Type      : %16s", b) == 1)
				a = "type";
			else if (sscanf(s, "Spec Version   : %16s", b) == 1)
				a = "spec";
			else if (sscanf(s, "Num. of Blocks : %d", &size) == 1) {
				a = "size";
				snprintf(b, sizeof(b), "%lld", ((unsigned long long)size) * 512);
			}
			else if (sscanf(s, "Voltage Range  : %16s", b) == 1)
				a = "volt";
			else if (sscanf(s, "Manufacture ID : %16s", b) == 1)
				a = "manuf";
			else if (sscanf(s, "Application ID : %16s", b) == 1)
				a = "appl";
			else if (sscanf(s, "Product Name   : %16s", b) == 1)
				a = "prod";
			else if (sscanf(s, "Revision       : %16s", b) == 1)
				a = "rev";
			else if (sscanf(s, "Serial Number  : %16s", b) == 1)
				a = "serial";
			else if (sscanf(s, "Manu. Date     : %8c", b) == 1) {
				a = "date";
				b[9] = 0;
			}
			else
				continue;

			web_printf(size == 1 ? "%s\t%s: '%s'" : "%s\t%s: %s", n ? ",\n" : "", a, b);
			n++;
		}
		fclose(f);
	}
	web_puts("\n};\n");
}
#endif

void asp_wanup(int argc, char **argv)
{
	char prefix[] = "wanXX";
	unsigned int i;

	for (i = 1; i <= MWAN_MAX; i++) {
		snprintf(prefix, sizeof(prefix), (i == 1 ? "wan" : "wan%u"), i);
		web_puts(check_wanup(prefix) ? (i == 1 ? "1" : ",1") : (i == 1 ? "0" : ",0"));
	}
}

void asp_wanstatus(int argc, char **argv)
{
	const char *p;
	unsigned int i;
	char renew_file[64], wanconn_file[64];
	char prefix[] = "wanXX";

	for (i = 1; i <= MWAN_MAX; i++) {
		snprintf(prefix, sizeof(prefix), (i == 1 ? "wan" : "wan%u"), i);

		memset(renew_file, 0, sizeof(renew_file));
		snprintf(renew_file, sizeof(renew_file), "/var/lib/misc/%s_dhcpc.renewing", prefix);
		memset(wanconn_file, 0, sizeof(wanconn_file));
		snprintf(wanconn_file, sizeof(wanconn_file), "/var/lib/misc/%s.connecting", prefix);

		if ((using_dhcpc(prefix)) && (f_exists(renew_file)))
			p = "<b>Renewing...</b>";
		else if (check_wanup(prefix))
			p = "Connected";
		else if (f_exists(wanconn_file))
			p = "<b>Connecting...</b>";
		else
			p = "<b>Disconnected</b>";

		web_printf("%s%s'", (i == 1 ? "'" : ",'"), p);
	}
}

void asp_link_uptime(int argc, char **argv)
{
	char buf[64];
	long uptime;
	unsigned int i;
	char prefix[] = "wanXX";

	for (i = 1; i <= MWAN_MAX; i++) {
		snprintf(prefix, sizeof(prefix), (i == 1 ? "wan" : "wan%u"), i);
		memset(buf, 0, sizeof(buf)); /* reset */

		if (check_wanup(prefix)) {
			uptime = check_wanup_time(prefix); /* get wanX uptime */
			reltime(uptime, buf, sizeof(buf));
		}
		else
			strlcpy(buf, NOT_AVAIL, sizeof(buf));

		web_printf("%s%s'", (i == 1 ? "'" : ",'"), buf);
	}
}

void asp_rrule(int argc, char **argv)
{
	char s[32];
	int i;

	i = nvram_get_int("rruleN");
	web_puts("\nrrule = '");
	snprintf(s, sizeof(s), "rrule%d", i);
	web_putj_utf8(nvram_safe_get(s));
	web_printf("';\nrruleN = %d;\n", i);
}

void asp_compmac(int argc, char **argv)
{
	char mac[32];
	char ifname[32];

	if (get_client_info(mac, ifname))
		web_puts(mac);
}

void asp_ident(int argc, char **argv)
{
	web_puth(nvram_safe_get("router_name"));
}

void asp_statfs(int argc, char **argv)
{
	struct statfs sf;
	int mnt;

	if (argc != 2)
		return;

	/* used for /cifs/, /jffs/... if it returns squashfs type, assume it's not mounted */
	if ((statfs(argv[0], &sf) != 0) || (sf.f_type == 0x73717368)
#ifdef TCONFIG_RTNPLUS
	    || (sf.f_type == 0x71736873)
#endif
#ifdef TOMATO64
	    /* not a CIFS mount: SMB1 statfs reports CIFS_SUPER_MAGIC, SMB2/3 reports SMB2_SUPER_MAGIC */
	    || ((sf.f_type != 0xff534d42) && (sf.f_type != 0xfe534d42))
#endif /* TOMATO64 */
	) {
		mnt = 0;
		memset(&sf, 0, sizeof(sf));
#ifdef TCONFIG_JFFS2
		/* for jffs, try to get total size from mtd partition */
		if ((strncmp(argv[1], "jffs", 4) == 0) || (strncmp(argv[1], "brcmnand", 8) == 0)) {
			int part;

			if (mtd_getinfo(argv[1], &part, (int *)&sf.f_blocks))
				sf.f_bsize = 1;
		}
#endif
	}
	else
		mnt = 1;

	web_printf("\n%s = {\n"
	           "\tmnt: %d,\n"
	           "\tsize: %llu,\n"
	           "\tfree: %llu\n"
	           "};\n",
	           argv[1], mnt,
	           ((uint64_t)sf.f_bsize * sf.f_blocks),
	           ((uint64_t)sf.f_bsize * sf.f_bfree));
}

void asp_notice(int argc, char **argv)
{
	char s[64], buf[2048];

	if (argc != 1)
		return;

	if ((strstr(argv[0], "/") > 0) || (strstr(argv[0], ".") > 0))
		return;

	snprintf(s, sizeof(s), "/var/notice/%s", argv[0]);
	if (f_read_string(s, buf, sizeof(buf)) <= 0)
		return;

	web_putj(buf);
}

void wo_wakeup(char *url)
{
	char *mac;
	char *p;
	char *end;
	char buf[16];
	int i;

	if ((mac = webcgi_get("mac")) != NULL) {
		end = mac + strlen(mac);
		while (mac < end) {
			while ((*mac == ' ') || (*mac == '\t') || (*mac == '\r') || (*mac == '\n')) ++mac;
			if (*mac == 0)
				break;

			p = mac;
			while ((*p != 0) && (*p != ' ') && (*p != '\r') && (*p != '\n'))
				++p;

			*p = 0;

			eval("ether-wake", "-b", "-i", nvram_safe_get("lan_ifname"), mac);
			for (i = 1; i < BRIDGE_COUNT; i++) {
				char *ifname = bridge_nvram_get(i, "ifname", buf, sizeof(buf));
				if (*ifname)
					eval("ether-wake", "-b", "-i", ifname, mac);
			}
			mac = p + 1;
		}
	}
	common_redirect();
}

void asp_dns(int argc, char **argv)
{
	char s[1024];
	int i;
	unsigned int k;
	const dns_list_t *dns;
	char prefix[] = "wanXX";

	for (k = 1; k <= MWAN_MAX; k++) {
		snprintf(prefix, sizeof(prefix), (k == 1 ? "wan" : "wan%u"), k);
		dns = get_dns(prefix); /* static buffer */

		memset(s, 0, sizeof(s));
		if (k == 1)
			strlcpy(s, "[", sizeof(s));
		else
			strlcpy(s, ",[", sizeof(s));

		for (i = 0 ; i < dns->count; ++i)
			snprintf(s + strlen(s), sizeof(s) - strlen(s), "%s'%s:%u'", (i ? "," : ""), inet_ntoa(dns->dns[i].addr), dns->dns[i].port);

		strlcat(s, "]", sizeof(s));
		web_puts(s);
	}
}

int resolve_addr(const char *ip, char *host)
{
	struct addrinfo hints;
	struct addrinfo *res;
	int ret;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = SOCK_STREAM;

	ret = getaddrinfo(ip, NULL, &hints, &res);
	if (ret == 0) {
		ret = getnameinfo(res->ai_addr, res->ai_addrlen, host, NI_MAXHOST, NULL, 0, 0);
		freeaddrinfo(res);
	}

	return ret;
}

void wo_resolve(char *url)
{
	char host[NI_MAXHOST];
	char *p, *ip, *js, *js_ip;
	char comma;

	comma = ' ';
	web_puts("\nresolve_data = [\n");
	if ((p = webcgi_get("ip")) != NULL) {
		while ((ip = strsep(&p, ",")) != NULL) {
			if (resolve_addr(ip, host) != 0)
				continue;

			js_ip = js_string(ip);
			js = js_string(host);
			web_printf("%c['%s','%s']", comma, js_ip ? js_ip : "", js ? js : "");
			free(js_ip);
			free(js);
			comma = ',';
		}
	}
	web_puts("];\n");
}

#ifdef TCONFIG_STUBBY
void asp_stubby_presets(int argc, char **argv)
{
	FILE *fp;
	char buf[256], *datafile, *ptr, *item, *lsep, *fsep;

	if (argc != 1)
		return;

	if (!strcmp(argv[0], "dot"))
		datafile = "/rom/dot-servers.dat";
	else
		return;

	if (!(fp = fopen(datafile, "r")))
		return;

	for (lsep = ""; (ptr = fgets(buf, sizeof(buf), fp)) != NULL;) {
		buf[sizeof(buf) - 1] = '\0';
		ptr = strsep(&ptr, "#\n");
		if (*ptr == '\0')
			continue;

		web_printf("%s[", lsep);
		for (fsep = ""; (item = strsep(&ptr, ",")) != NULL;) {
			web_printf("%s\"%s\"", fsep, item);
			fsep = ",";
		}
		web_puts("]");
		lsep = ",";
	}

	fclose(fp);
}
#endif

#ifdef TCONFIG_DNSCRYPT
void asp_dnscrypt_presets(int argc, char **argv)
{
	FILE *fp;
	char line[512];
	char *escaped, *name1, *dnssec, *logs, *a, *b, *c, *d, *e, *f;
	char comma = ' ';
	const char *selected = nvram_safe_get("dnscrypt_resolver");
	const char *path = dnscrypt_list_path();
	dnscrypt_saved_t saved;
	int found = 0;
	int have;

	if (argc == 1 && !strcmp(argv[0], "published")) {
		unsigned long checked, published;
		char sep, end;

		/* The updater stores the check time followed by the signed publication time */
		if (!strcmp(path, DNSCRYPT_LIST_CACHE) && nvram_get_int("dnscrypt_proxy") &&
		    nvram_get_int("dnscrypt_update") && !nvram_get_int("dnscrypt_manual") &&
		    pidof("dnscrypt-proxy") > 0 && !f_exists(DNSCRYPT_LIST_CACHE ".tmp") &&
		    (fp = fopen(DNSCRYPT_LIST_CACHE ".state", "r")) != NULL) {
			if (fscanf(fp, "%10lu%c%10lu%c", &checked, &sep, &published, &end) == 4 &&
			    sep == ' ' && end == '\n' && checked && published)
				web_printf("%lu", published);
			fclose(fp);
		}
		return;
	}

	have = strcmp(path, DNSCRYPT_LIST_ALT) && dnscrypt_saved(selected, &saved);

	if ((fp = fopen(path, "r")) != NULL) {
		if (fgets(line, sizeof(line), fp)) {
			while (fgets(line, sizeof(line), fp)) {
				name1 = dnssec = logs = NULL;
				if (vstrsep(line, ",", &name1, &a, &b, &c, &d, &e, &f, &dnssec, &logs) < 9 || !name1 || !*name1 || !dnssec || !*dnssec || !logs || !*logs)
					continue;

				if (!strcmp(name1, selected)) {
					found = 1;
					if (have && !strcmp(path, "/etc/dnscrypt-resolvers.csv")) {
						dnssec = saved.dnssec;
						logs = saved.nolog;
					}
				}
				web_printf("%c['%s','%s (DNSSEC:%s NOLOGS:%s)']", comma, name1, name1, dnssec, logs);
				comma = ',';
			}
		}
		fclose(fp);
	}

	if (have && !found)
		web_printf("%c['%s','%s (DNSSEC:%s NOLOGS:%s) [saved]']", comma, selected, selected, saved.dnssec, saved.nolog);
	else if (!found && *selected && nvram_get_int("dnscrypt_proxy") && !nvram_get_int("dnscrypt_manual")) {
		/* Do not silently select the first row on an upgrade from a name-only configuration */
		escaped = js_string(selected);
		if (escaped) {
			web_printf("%c['%s','%s [unavailable]']", comma, escaped, escaped);
			free(escaped);
		}
	}
}
#endif

#ifdef TOMATO64
void asp_cpufreq(int argc, char **argv)
{
	char buf[256];
	char gov[64];
	char *p, *token;
	int first;

	web_puts("\ncpufreq = {\n");

	if (f_read_string("/sys/devices/system/cpu/cpu0/cpufreq/scaling_available_governors", buf, sizeof(buf)) <= 0) {
		web_puts("\tsupported: 0\n};\n");
		return;
	}

	/* trim trailing whitespace */
	for (p = buf + strlen(buf) - 1; p >= buf && (*p == ' ' || *p == '\n'); p--)
		*p = '\0';

	web_puts("\tsupported: 1,\n");

	gov[0] = '\0';
	if (f_read_string("/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor", gov, sizeof(gov)) > 0) {
		for (p = gov + strlen(gov) - 1; p >= gov && (*p == ' ' || *p == '\n'); p--)
			*p = '\0';
	}
	web_printf("\tcurrent_governor: '%s',\n", gov);

	web_puts("\tavailable_governors: [");
	first = 1;
	p = buf;
	while ((token = strsep(&p, " ")) != NULL) {
		if (*token == '\0')
			continue;
		web_printf("%s'%s'", first ? "" : ",", token);
		first = 0;
	}
	web_puts("]\n};\n");
}
#endif /* TOMATO64 */
