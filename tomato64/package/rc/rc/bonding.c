/*
 * bonding.c
 *
 * Advanced > Bonding: link aggregation over front-panel ports.
 *
 * Each record of bond_list becomes bondN, in record order; an empty record is
 * an unused number, so the bonds after it keep theirs. A bond is a port
 * like any other once it exists: the web UI writes bondN / bondN.VID into
 * lan*_ifnames and vlan*hwname in place of the members' ethN names, so
 * start_vlan() and start_lan() pick it up unchanged. All that happens here
 * is creating the bond devices and enslaving their members, before
 * start_vlan(), and deleting them after stop_vlan().
 *
 * A bond can be the WAN the same way: wan*_ifnameX is then bondN / bondN.VID.
 *
 * bond_portgroups lists the ports that may be bonded, one group per switch
 * (or stand-alone NIC); a bond that names a port outside every group is
 * skipped. A bond may span groups; it is then forwarded in software.
 *
 * bond_hwxor lists the ports whose switch offloads static (balance-xor)
 * bonds. The switch driver refuses that offload for a bond that also has a
 * member on another device, but it can only see the members enslaved before
 * its own ports, so ports outside bond_hwxor are enslaved first.
 */

#include "rc.h"

#include <net/ethernet.h>

#ifdef TOMATO64_HAS_BONDING

/* needed by logmsg() */
#define LOGMSG_DISABLE	DISABLE_SYSLOG_OS
#define LOGMSG_NVDEBUG	"bonding_debug"

#define BOND_MAX	4	/* the YT9224 has four LAG groups */
#define BOND_PORTS_MAX	8

struct bond_cfg {
	int ports[BOND_PORTS_MAX];
	int nports;
	char mode[16];
	char hash[16];
	char lacp_rate[8];
	int miimon;
	int min_links;
	int primary;
};

/* Group number of a port in a group list ("0,2,3 6,7"), or -1 */
static int bond_port_group_in(const char *var, int port)
{
	char buf[128], *p, *grp, *tok, *q;
	int g = 0;

	strlcpy(buf, nvram_safe_get(var), sizeof(buf));
	p = buf;
	while ((grp = strsep(&p, " ")) != NULL) {
		if (!*grp)
			continue;
		q = grp;
		while ((tok = strsep(&q, ",")) != NULL) {
			if (*tok && atoi(tok) == port)
				return g;
		}
		g++;
	}
	return -1;
}

static int bond_port_group(int port)
{
	return bond_port_group_in("bond_portgroups", port);
}

static int bond_port_hwxor(int port)
{
	return bond_port_group_in("bond_hwxor", port) >= 0;
}

static int valid_choice(const char *s, const char *const *list)
{
	for (; *list; list++)
		if (strcmp(s, *list) == 0)
			return 1;
	return 0;
}

/* Parse one '<'-separated record; returns 1 if it describes a usable bond */
static int bond_parse(char *rec, struct bond_cfg *b)
{
	static const char *const modes[] = { "802.3ad", "balance-xor", "active-backup", NULL };
	static const char *const hashes[] = { "layer2", "layer2+3", "layer3+4", NULL };
	char *f[7] = { NULL };
	char *p, *tok;
	int i;

	memset(b, 0, sizeof(*b));
	b->primary = -1;

	for (i = 0; i < 7; i++)
		f[i] = strsep(&rec, "<");
	if (!f[0] || !f[1])
		return 0;

	p = f[0];
	while ((tok = strsep(&p, " ")) != NULL) {
		int port;

		if (!*tok)
			continue;
		port = atoi(tok);
		if (bond_port_group(port) < 0 || b->nports >= BOND_PORTS_MAX)
			return 0;
		b->ports[b->nports++] = port;
	}
	if (b->nports < 2)
		return 0;

	strlcpy(b->mode, f[1], sizeof(b->mode));
	if (!valid_choice(b->mode, modes))
		return 0;

	strlcpy(b->hash, (f[2] && *f[2]) ? f[2] : "layer2+3", sizeof(b->hash));
	if (!valid_choice(b->hash, hashes))
		strlcpy(b->hash, "layer2+3", sizeof(b->hash));

	strlcpy(b->lacp_rate, (f[3] && strcmp(f[3], "slow") == 0) ? "slow" : "fast", sizeof(b->lacp_rate));
	b->miimon = (f[4] && *f[4]) ? atoi(f[4]) : 100;
	if (b->miimon < 10 || b->miimon > 10000)
		b->miimon = 100;
	b->min_links = (f[5] && *f[5]) ? atoi(f[5]) : 0;
	if (b->min_links < 0 || b->min_links > b->nports)
		b->min_links = 0;
	if (f[6] && *f[6])
		b->primary = atoi(f[6]);

	return 1;
}

/* The MAC address of the WAN that is this bond, untagged, or "" if none is.
 * (With a tagged WAN the address goes on bondN.VID; see store_wan_if_to_nvram,
 * which has the same default for an empty wanX_mac.) */
static const char *bond_wan_mac(const char *bond, char *buf, size_t size)
{
	char prefix[8], tmp[32], ports[128];
	unsigned char ea[ETHER_ADDR_LEN];
	const char *mac;
	int i;

	for (i = 1; i <= MWAN_MAX; i++) {
		get_wan_prefix(i, prefix, sizeof(prefix));
		wan_ports(prefix_nvram_get(prefix, "ifnameX", tmp, sizeof(tmp)), ports, sizeof(ports));
		if (strcmp(ports, bond) != 0)
			continue;
		mac = prefix_nvram_get(prefix, "mac", tmp, sizeof(tmp));
		if (ether_atoe(mac, ea))
			return mac;
		/* lan_hwaddr is still the base address here: start_lan() gives br0
		 * base +32, and lan_hwaddr is that from then on */
		strlcpy(buf, nvram_safe_get("lan_hwaddr"), size);
		if (!ether_atoe(buf, ea))
			return "";
		inc_mac(buf, 32 + get_wan_unit(prefix) + 15, size);
		return buf;
	}
	return "";
}

static void bond_create(int unit, const struct bond_cfg *b)
{
	char bond[8], ifname[8], tmp[16], min_links[8], macbuf[18];
	const char *mac;
	int i, pass;

	snprintf(bond, sizeof(bond), "bond%d", unit);

	/* CONFIG_BONDING=y makes a bond0 at boot; start from a clean device so
	 * the mode, which can only change while it has no slaves, takes */
	eval("ip", "link", "del", bond);

	snprintf(tmp, sizeof(tmp), "%d", b->miimon);
	if (strcmp(b->mode, "802.3ad") == 0) {
		snprintf(min_links, sizeof(min_links), "%d", b->min_links);
		eval("ip", "link", "add", bond, "type", "bond", "mode", "802.3ad",
		     "miimon", tmp, "lacp_rate", (char *)b->lacp_rate,
		     "xmit_hash_policy", (char *)b->hash, "min_links", min_links);
	}
	else if (strcmp(b->mode, "balance-xor") == 0)
		eval("ip", "link", "add", bond, "type", "bond", "mode", "balance-xor",
		     "miimon", tmp, "xmit_hash_policy", (char *)b->hash);
	else
		eval("ip", "link", "add", bond, "type", "bond", "mode", "active-backup",
		     "miimon", tmp);

	/* Set the WAN's address while the bond is empty: the ports take it over as
	 * they join. Later on, a port that is up may refuse to change. */
	mac = bond_wan_mac(bond, macbuf, sizeof(macbuf));
	if (*mac)
		eval("ip", "link", "set", bond, "address", (char *)mac);

	/* pass 0: ports without switch LAG offload, pass 1: the rest (see top) */
	for (pass = 0; pass < 2; pass++) {
		for (i = 0; i < b->nports; i++) {
			if (bond_port_hwxor(b->ports[i]) != pass)
				continue;
			snprintf(ifname, sizeof(ifname), "eth%d", b->ports[i]);
			/* a member must be down, and out of any bridge, to be enslaved */
			eval("ip", "link", "set", ifname, "nomaster");
			eval("ip", "link", "set", ifname, "down");
			if (eval("ip", "link", "set", ifname, "master", bond) != 0)
				logmsg(LOG_WARNING, "%s: could not add %s", bond, ifname);
		}
	}

	if (strcmp(b->mode, "active-backup") == 0 && b->primary >= 0) {
		snprintf(ifname, sizeof(ifname), "eth%d", b->primary);
		eval("ip", "link", "set", bond, "type", "bond", "primary", ifname);
	}

	eval("ip", "link", "set", bond, "up");
	for (i = 0; i < b->nports; i++) {
		snprintf(ifname, sizeof(ifname), "eth%d", b->ports[i]);
		eval("ip", "link", "set", ifname, "up");
	}

	logmsg(LOG_INFO, "%s: %s over %d ports", bond, b->mode, b->nports);
}

/* Create the bonds in bond_list. Runs before start_vlan(). */
void start_bonding(void)
{
	char *buf, *p, *rec;
	struct bond_cfg b;
	int unit = 0;

	if (!*nvram_safe_get("bond_portgroups"))
		return;

	/* strsep() writes into its input: split a copy, not nvram_get()'s cached buffer */
	if (!(buf = strdup(nvram_safe_get("bond_list"))))
		return;

	p = buf;
	while ((rec = strsep(&p, ">")) != NULL && unit < BOND_MAX) {
		if (!*rec) {
			unit++;
			continue;
		}
		if (bond_parse(rec, &b))
			bond_create(unit, &b);
		else
			logmsg(LOG_WARNING, "bond%d: invalid configuration, skipped", unit);
		unit++;
	}

	free(buf);
}

/* Delete every bond device, releasing the members. Runs after stop_vlan(). */
void stop_bonding(void)
{
	char masters[256], *p, *bond;

	if (!*nvram_safe_get("bond_portgroups"))
		return;

	if (f_read_string("/sys/class/net/bonding_masters", masters, sizeof(masters)) <= 0)
		return;

	p = masters;
	while ((bond = strsep(&p, " \n")) != NULL) {
		if (*bond)
			eval("ip", "link", "del", bond);
	}
}

/* bondN itself, not a VLAN on it */
int is_bond(const char *ifname)
{
	return strncmp(ifname, "bond", 4) == 0 && strchr(ifname, '.') == NULL;
}

#else /* !TOMATO64_HAS_BONDING */

void start_bonding(void) {}
void stop_bonding(void) {}
int is_bond(const char *ifname) { return 0; }

#endif /* TOMATO64_HAS_BONDING */
