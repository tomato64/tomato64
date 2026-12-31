/*
 * wan_bridge.c
 *
 * A WAN made of several ports (Advanced > VLAN).
 *
 * The VLAN page writes the WAN's ports to wan*_ifnameX, separated by spaces:
 * ethN, ethN.VID, or bondN / bondN.VID for a bond. A single name is the WAN
 * interface itself. Several are put in a bridge, wanbr0 for WAN0 and so on,
 * and that bridge is the WAN interface.
 *
 * It must not be called br<something>: the firewall and the policy routing
 * rules match LAN bridges with "-i br+".
 *
 * Hooks into the rest of rc: store_wan_if_to_nvram(), start_wan_if() and
 * stop_wan_if() in wan.c.
 */

#include "rc.h"

#include <sys/ioctl.h>

/* needed by logmsg() */
#define LOGMSG_DISABLE	DISABLE_SYSLOG_OS
#define LOGMSG_NVDEBUG	"wan_debug"

#define WAN_BRIDGE_PREFIX	"wanbr"

int is_wan_bridge(const char *ifname)
{
	return strncmp(ifname, WAN_BRIDGE_PREFIX, sizeof(WAN_BRIDGE_PREFIX) - 1) == 0;
}

/* Copy the port names in <s> to <out>, one space between them; returns how
 * many there are. Older versions of the VLAN page left the spaces out
 * ("eth0.10eth1.10"): a name that starts right after a digit is a new one. */
int wan_ports(const char *s, char *out, size_t size)
{
	size_t n = 0;
	int count = 0, inword = 0;
	const char *p;

	for (p = s; *p; p++) {
		if (*p == ' ') {
			inword = 0;
			continue;
		}
		if (inword && isdigit((unsigned char)p[-1]) &&
		    (strncmp(p, "eth", 3) == 0 || strncmp(p, "bond", 4) == 0))
			inword = 0;
		if (n + 3 > size)
			break;
		if (!inword) {
			if (count++)
				out[n++] = ' ';
			inword = 1;
		}
		out[n++] = *p;
	}
	out[n] = 0;

	return count;
}

/* The name of the WAN interface for a wan*_ifnameX value */
const char *wan_port_ifname(char *prefix, const char *ifnameX, char *buf, size_t size)
{
	char ports[128];

	if (wan_ports(ifnameX, ports, sizeof(ports)) > 1)
		snprintf(buf, size, WAN_BRIDGE_PREFIX "%d", get_wan_unit(prefix) - 1);
	else
		strlcpy(buf, ports, size);

	return buf;
}

/* Delete the bridge and take its ports down. Goes by what is in the bridge,
 * as wan*_ifnameX may have been changed since it was made. */
void stop_wan_bridge(const char *ifname)
{
	char path[64];
	struct dirent *de;
	DIR *d;

	if (!is_wan_bridge(ifname))
		return;

	snprintf(path, sizeof(path), "/sys/class/net/%s/brif", ifname);
	if ((d = opendir(path)) == NULL)
		return;

	while ((de = readdir(d)) != NULL) {
		if (de->d_name[0] != '.')
			ifconfig(de->d_name, 0, NULL, NULL);
	}
	closedir(d);

	ifconfig(ifname, 0, NULL, NULL);
	eval("brctl", "delbr", (char *)ifname);
}

/* Make the bridge and put the WAN's ports in it */
void start_wan_bridge(char *prefix, const char *ifname)
{
	char ports[128], tmp[64], *p, *port;

	if (!is_wan_bridge(ifname))
		return;

	stop_wan_bridge(ifname);

	eval("brctl", "addbr", (char *)ifname);
	eval("brctl", "setfd", (char *)ifname, "0");
	eval("brctl", "stp", (char *)ifname, "0");

	wan_ports(prefix_nvram_get(prefix, "ifnameX", tmp, sizeof(tmp)), ports, sizeof(ports));
	p = ports;
	while ((port = strsep(&p, " ")) != NULL) {
		if (ifconfig(port, IFUP | IFF_ALLMULTI, NULL, NULL) != 0 ||
		    eval("brctl", "addif", (char *)ifname, port) != 0)
			logmsg(LOG_WARNING, "%s: could not add %s", ifname, port);
	}

	/* the ports keep their own MAC addresses, the bridge gets the WAN's
	 * (same default as in store_wan_if_to_nvram() when wanX_mac is empty) */
	strlcpy(tmp, prefix, sizeof(tmp));
	strlcat(tmp, "_mac", sizeof(tmp));
	set_mac(ifname, tmp, (get_wan_unit(prefix) + 15));
}

/* Raise the MTU of the bridge's ports, and of what their VLANs sit on. A
 * bridge drops frames larger than the port they leave by. */
void set_wan_bridge_mtu(char *prefix, const char *ifname, int mtu)
{
	char ports[128], tmp[64], *p, *port, *dot;
	struct ifreq ifr;
	int s, pass;

	if (!is_wan_bridge(ifname) || (s = socket(AF_INET, SOCK_DGRAM, 0)) < 0)
		return;

	wan_ports(prefix_nvram_get(prefix, "ifnameX", tmp, sizeof(tmp)), ports, sizeof(ports));
	p = ports;
	while ((port = strsep(&p, " ")) != NULL) {
		dot = strchr(port, '.');
		for (pass = dot ? 0 : 1; pass < 2; pass++) {
			memset(&ifr, 0, sizeof(ifr));
			strlcpy(ifr.ifr_name, port, sizeof(ifr.ifr_name));
			if (pass == 0)
				ifr.ifr_name[dot - port] = 0;
			/* never lower it: the device may carry LAN VLANs too */
			if (ioctl(s, SIOCGIFMTU, &ifr) == 0 && ifr.ifr_mtu >= mtu)
				continue;
			ifr.ifr_mtu = mtu;
			if (ioctl(s, SIOCSIFMTU, &ifr) != 0)
				logmsg(LOG_WARNING, "Error setting MTU on %s to %d", ifr.ifr_name, mtu);
		}
	}
	close(s);
}
