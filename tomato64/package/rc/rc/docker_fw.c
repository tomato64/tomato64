/*
 * docker_fw.c
 *
 * Administration > Docker: firewall rules for containers.
 *
 * dockerd runs with "iptables": false, so Docker writes no rules at all and
 * Tomato's iptables-restore has nothing of Docker's to wipe. firewall.c
 * declares four chains and the jumps to them; this file fills the chains:
 *
 *   nat    DOCKER-DNAT  (PREROUTING) published ports, per allowed interface,
 *                                    and from containers to the router's
 *                                    addresses (hairpin)
 *   nat    DOCKER-OUT   (OUTPUT)     the same, for the router itself
 *   filter DOCKER-FWD   (FORWARD)    inbound to published ports; outbound
 *                                    per container (Internet, which LANs)
 *   filter DOCKER-IN    (INPUT)      containers to the router's DNS/NTP, or
 *                                    all of it (Router ticked);
 *                                    host-network container ports from WAN
 *
 * Rules are keyed on container IPs, read from dockerd by the Docker worker
 * and cached in DS_CONTAINERS, so start_firewall() can refill the chains
 * from the cache without asking dockerd (docker_fw_apply(0)), and the
 * worker refreshes the cache and refills them whenever containers start or
 * stop (docker_fw_apply(1)). Each refill is one "iptables-restore --noflush"
 * per table that empties the four chains and appends the new rules.
 *
 * Who may connect in (per published port, docker_expose):
 *   on<owner<proto<hport<from<src<desc>...
 *   from = comma list of wan, br0..br3 and vpn (every VPN server tunnel:
 *   WireGuard not set to External, OpenVPN TUN servers); src = optional
 *   comma list of addresses/CIDRs, each allowed ticked interface becomes one
 *   rule per source.
 *   A port with no enabled rule uses docker_expose_def (a "from" list).
 * What a container may reach (docker_access):
 *   owner<inet<lans>...   inet 1 = the Internet, lans = comma list of brN,
 *                         and "router": the router itself (its services,
 *                         host-network containers, other stacks' published
 *                         ports through the router's addresses).
 *   A container with no rule uses docker_access_def ("inet<lans").
 * owner = "stack/service" for a Compose container (survives re-creation),
 * else the container name.
 *
 * A container can always use its own stack's published ports through the
 * router's addresses (an app calling its own URL); other stacks' only with
 * "router". Such hairpin traffic is masqueraded in firewall.c so the replies
 * come back through the router, like the container traffic to the LAN
 * bridges (as stock Docker does), and the router's own connections to
 * 127.0.0.1:<published port>, which also need route_localnet on the
 * container bridges (set here).
 *
 * Containers in one stack share a bridge and reach each other directly;
 * that traffic never passes through iptables (bridge-nf-call-iptables=0).
 */

#include "rc.h"

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <signal.h>
#include <errno.h>
#include <dirent.h>

#ifdef TCONFIG_DOCKER

/* needed by logmsg() */
#define LOGMSG_DISABLE		DISABLE_SYSLOG_OS
#define LOGMSG_NVDEBUG		"docker_debug"

/* must match rc/docker.c */
#define DS			"/var/lib/dockerctl"
#define DS_CONTAINERS		DS "/containers"
#define DS_FW			DS "/fw.ipt"

#define CTR_MAX			128
#define PORTS_MAX		16
#define WAN_IFACES_MAX		(MWAN_MAX * 2)
#define LIST_MAX		64
#define SRC_MAX			16		/* "Only from" entries per port */
#define SRC_LEN			(SRC_MAX * 20)
#define VPN_IFACES_MAX		8
#define QUERY_WAIT		15	/* s for the docker CLI to answer */

/*
 * One line per running container, '|' separated:
 * name|compose project|compose service|network mode|IPs|ports
 * ports = "80/tcp=0.0.0.0:8080 ..." (container port/proto = host IP:host port)
 */
static const char inspect_format[] =
	"{{.Name}}|{{index .Config.Labels \"com.docker.compose.project\"}}|"
	"{{index .Config.Labels \"com.docker.compose.service\"}}|{{.HostConfig.NetworkMode}}|"
	"{{range .NetworkSettings.Networks}}{{.IPAddress}} {{end}}|"
	"{{range $p, $b := .NetworkSettings.Ports}}{{range $b}}{{$p}}={{.HostIp}}:{{.HostPort}} {{end}}{{end}}";

struct port {
	char proto[4];
	int cport;
	int hport;
};

struct ctr {
	char key[72];		/* stack/service, or the container name */
	char ip[16];
	int host;		/* network_mode: host */
	int nports;
	struct port port[PORTS_MAX];
	/* what it may reach (its docker_access rule, else the defaults) */
	int inet;
	int router;
	const char *lans;
};

struct iface {
	char name[IFNAMSIZ];
	char ip[16];
};

struct rule {			/* one docker_expose or docker_access entry */
	char owner[72];
	char proto[4];
	int hport;
	char from[64];		/* expose: wan,br0..; access: lans */
	char src[SRC_LEN];	/* expose only: comma list of addresses/CIDRs */
	int inet;		/* access only */
};

/* ---------------------------------------------------------------- helpers */

/* nvram value reduced to the characters of an IPv4 address or CIDR */
static void clean_addr(const char *in, char *out, size_t len, const char *def)
{
	size_t n = 0;

	for (; *in && n + 1 < len; in++) {
		if ((*in >= '0' && *in <= '9') || *in == '.' || *in == '/')
			out[n++] = *in;
	}
	out[n] = 0;

	if (n < 7)
		strlcpy(out, def, len);
}

void docker_fw_addr(char *out, size_t len)
{
	clean_addr(nvram_safe_get("docker_pool"), out, len, "172.31.0.0/16");
}

void docker_fw_bip(char *out, size_t len)
{
	clean_addr(nvram_safe_get("docker_bip"), out, len, "172.30.0.1/24");
}

static int is_ipv4(const char *s)
{
	int a, b, c, d;
	char x;

	return (sscanf(s, "%d.%d.%d.%d%c", &a, &b, &c, &d, &x) == 4) &&
	       a >= 0 && a <= 255 && b >= 0 && b <= 255 && c >= 0 && c <= 255 && d >= 0 && d <= 255;
}

/* an address or CIDR safe to put after -s: digits, dots, at most one slash */
static int is_src(const char *s)
{
	const char *p;
	int slash = 0;

	if (!*s || strlen(s) > 18)
		return 0;
	for (p = s; *p; p++) {
		if (*p == '/')
			slash++;
		else if (!((*p >= '0' && *p <= '9') || *p == '.'))
			return 0;
	}

	return slash <= 1;
}

/* the valid entries of a comma list of addresses/CIDRs, into OUT */
static int split_src(const char *list, char out[][20], int max)
{
	char buf[SRC_LEN], *p, *tok;
	int n = 0;

	strlcpy(buf, list, sizeof(buf));
	for (p = buf; (tok = strsep(&p, ",")) != NULL && n < max; ) {
		while (*tok == ' ')
			tok++;
		tok[strcspn(tok, " ")] = 0;
		if (is_src(tok))
			strlcpy(out[n++], tok, 20);
	}

	return n;
}

static int is_proto(const char *s)
{
	return (strcmp(s, "tcp") == 0) || (strcmp(s, "udp") == 0);
}

/* is TOKEN in the comma list LIST */
static int in_list(const char *list, const char *token)
{
	size_t n = strlen(token);
	const char *p = list;

	while (p && *p) {
		if ((strncmp(p, token, n) == 0) && (p[n] == ',' || p[n] == 0))
			return 1;
		if ((p = strchr(p, ',')) != NULL)
			p++;
	}

	return 0;
}

/* --------------------------------------------------------------- the state */

static int read_wans(struct iface *w, int max)
{
	char prefix[8];
	const wanface_list_t *wf;
	int unit, i, n = 0, mwan = nvram_get_int("mwan_num");

	if (mwan < 1 || mwan > MWAN_MAX)
		mwan = 1;

	for (unit = 1; unit <= mwan; unit++) {
		get_wan_prefix(unit, prefix, sizeof(prefix));
		if (get_wanx_proto(prefix) == WP_DISABLED || !check_wanup(prefix))
			continue;
		if ((wf = get_wanfaces(prefix)) == NULL)
			continue;
		for (i = 0; i < wf->count && n < max; i++) {
			if (!*(wf->iface[i].name))
				continue;
			strlcpy(w[n].name, wf->iface[i].name, sizeof(w[n].name));
			strlcpy(w[n].ip, is_ipv4(wf->iface[i].ip) ? wf->iface[i].ip : "", sizeof(w[n].ip));
			n++;
		}
	}

	return n;
}

static int read_lans(struct iface *l, int max)
{
	char key[32];
	const char *ifname, *ip;
	unsigned int br;
	int n = 0;

	for (br = 0; br < BRIDGE_COUNT && n < max; br++) {
		ifname = bridge_nvram_get(br, "ifname", key, sizeof(key));
		if (strncmp(ifname, "br", 2) != 0)
			continue;
		ip = bridge_nvram_get(br, "ipaddr", key, sizeof(key));
		if (!is_ipv4(ip))
			continue;
		strlcpy(l[n].name, ifname, sizeof(l[n].name));
		strlcpy(l[n].ip, ip, sizeof(l[n].ip));
		n++;
	}

	return n;
}

/*
 * The VPN server tunnels, for the "vpn" tick: WireGuard interfaces not set to
 * 'External - VPN Provider' (wgN_com 3 is a client of a provider: what comes
 * in there is internet traffic) and OpenVPN TUN servers (a TAP server is
 * bridged into a LAN, so that LAN's tick covers it). Enabled or not: a rule
 * on an interface that does not exist matches nothing until it comes up.
 */
static int read_vpns(struct iface *v, int max)
{
	int n = 0;
#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
	char key[32];
	int unit;
#endif

#ifdef TCONFIG_WIREGUARD
	for (unit = 0; unit < WG_INTERFACE_MAX && n < max; unit++) {
		snprintf(key, sizeof(key), "wg%d_com", unit);
		if (nvram_get_int(key) == 3)
			continue;
		memset(&v[n], 0, sizeof(v[n]));
		snprintf(v[n++].name, sizeof(v[0].name), "wg%d", unit);
	}
#endif
#ifdef TCONFIG_OPENVPN
	for (unit = 1; unit <= OVPN_SERVER_MAX && n < max; unit++) {
		snprintf(key, sizeof(key), "vpns%d_if", unit);
		if (!nvram_match(key, "tun"))
			continue;
		memset(&v[n], 0, sizeof(v[n]));
		snprintf(v[n++].name, sizeof(v[0].name), "tun%d", unit + 20); /* OVPN_SERVER_BASEIF */
	}
#endif

	return n;
}

static int read_containers(struct ctr *c, int max)
{
	char line[1024];
	char *f[6], *p, *tok, *eq, *colon, *save;
	FILE *fp;
	int n = 0, i, k;

	if ((fp = fopen(DS_CONTAINERS, "r")) == NULL)
		return 0;

	while (n < max && fgets(line, sizeof(line), fp)) {
		line[strcspn(line, "\r\n")] = 0;

		p = line;
		for (i = 0; i < 6; i++)
			f[i] = strsep(&p, "|");
		if (!f[5])
			continue;

		memset(&c[n], 0, sizeof(c[n]));
		if (*f[1] && *f[2])
			snprintf(c[n].key, sizeof(c[n].key), "%s/%s", f[1], f[2]);
		else
			strlcpy(c[n].key, (*f[0] == '/') ? f[0] + 1 : f[0], sizeof(c[n].key));
		c[n].host = (strcmp(f[3], "host") == 0);

		for (tok = strtok_r(f[4], " ", &save); tok; tok = strtok_r(NULL, " ", &save)) {
			if (is_ipv4(tok)) {
				strlcpy(c[n].ip, tok, sizeof(c[n].ip));
				break;
			}
		}

		/* "80/tcp=0.0.0.0:8080"; "80/tcp=:::8080" (the IPv6 twin) is left out */
		for (tok = strtok_r(f[5], " ", &save); tok && c[n].nports < PORTS_MAX; tok = strtok_r(NULL, " ", &save)) {
			struct port *pt = &c[n].port[c[n].nports];

			if ((eq = strchr(tok, '=')) == NULL || (colon = strrchr(eq, ':')) == NULL)
				continue;
			*eq = 0;
			*colon = 0;
			if (strchr(eq + 1, ':'))
				continue;
			if (sscanf(tok, "%d/%3s", &pt->cport, pt->proto) != 2 || !is_proto(pt->proto))
				continue;
			pt->hport = atoi(colon + 1);
			if (pt->cport < 1 || pt->cport > 65535 || pt->hport < 1 || pt->hport > 65535)
				continue;
			for (k = 0; k < c[n].nports; k++) {
				if (c[n].port[k].hport == pt->hport && strcmp(c[n].port[k].proto, pt->proto) == 0)
					break;
			}
			if (k == c[n].nports)
				c[n].nports++;
		}

		if (c[n].ip[0] || c[n].host)
			n++;
	}
	fclose(fp);

	return n;
}

/* docker_expose: on<owner<proto<hport<from<src<desc */
static int read_expose(struct rule *r, int max)
{
	char *nv, *nvp, *b, *on, *owner, *proto, *hport, *from, *src, *desc;
	int n = 0;

	if ((nv = nvp = strdup(nvram_safe_get("docker_expose"))) == NULL)
		return 0;

	while ((b = strsep(&nvp, ">")) != NULL && n < max) {
		if (vstrsep(b, "<", &on, &owner, &proto, &hport, &from, &src, &desc) < 6 || *on != '1')
			continue;
		if (!is_proto(proto) || atoi(hport) < 1 || atoi(hport) > 65535)
			continue;
		memset(&r[n], 0, sizeof(r[n]));
		strlcpy(r[n].owner, owner, sizeof(r[n].owner));
		strlcpy(r[n].proto, proto, sizeof(r[n].proto));
		r[n].hport = atoi(hport);
		strlcpy(r[n].from, from, sizeof(r[n].from));
		strlcpy(r[n].src, src, sizeof(r[n].src)); /* entries are checked by split_src() */
		n++;
	}
	free(nv);

	return n;
}

/* docker_access: owner<inet<lans */
static int read_access(struct rule *r, int max)
{
	char *nv, *nvp, *b, *owner, *inet, *lans;
	int n = 0;

	if ((nv = nvp = strdup(nvram_safe_get("docker_access"))) == NULL)
		return 0;

	while ((b = strsep(&nvp, ">")) != NULL && n < max) {
		if (vstrsep(b, "<", &owner, &inet, &lans) < 3 || !*owner)
			continue;
		memset(&r[n], 0, sizeof(r[n]));
		strlcpy(r[n].owner, owner, sizeof(r[n].owner));
		r[n].inet = (*inet == '1');
		strlcpy(r[n].from, lans, sizeof(r[n].from));
		n++;
	}
	free(nv);

	return n;
}

/* ------------------------------------------------------------- the rules */

/*
 * Inbound rules of one published port: DNAT per allowed interface, and per
 * source when "Only from" is set. Only from filled in but with no valid entry
 * allows nobody, never anyone.
 */
static int write_port(FILE *nat, FILE *flt, const struct ctr *c, const struct port *pt, const char *from, const char *src,
                      const struct iface *wan, int nwan, const struct iface *lan, int nlan,
                      const struct iface *vpn, int nvpn)
{
	char srcs[SRC_MAX][20], s[32];
	int i, j, k, ns, any = 0;

	ns = split_src(src, srcs, SRC_MAX);
	if (*src && ns == 0)
		ns = -1;

	for (k = 0; ns >= 0 && k < (ns ? ns : 1); k++) {
		snprintf(s, sizeof(s), "%s%s", (ns ? "-s " : ""), (ns ? srcs[k] : ""));

		if (in_list(from, "wan")) {
			for (i = 0; i < nwan; i++) {
				fprintf(nat, "-A DOCKER-DNAT -i %s -p %s --dport %d %s -j DNAT --to-destination %s:%d\n",
				        wan[i].name, pt->proto, pt->hport, s, c->ip, pt->cport);
				any = 1;
			}
		}

		for (i = 0; i < nlan; i++) {
			if (!in_list(from, lan[i].name))
				continue;
			/* http://<router's LAN IP>:hport */
			fprintf(nat, "-A DOCKER-DNAT -i %s -d %s -p %s --dport %d %s -j DNAT --to-destination %s:%d\n",
			        lan[i].name, lan[i].ip, pt->proto, pt->hport, s, c->ip, pt->cport);
			/* and http://<WAN IP>:hport from that LAN (NAT loopback) */
			for (j = 0; j < nwan; j++) {
				if (wan[j].ip[0])
					fprintf(nat, "-A DOCKER-DNAT -i %s -d %s -p %s --dport %d %s -j DNAT --to-destination %s:%d\n",
					        lan[i].name, wan[j].ip, pt->proto, pt->hport, s, c->ip, pt->cport);
			}
			any = 1;
		}

		/* VPN clients: to any of the router's addresses (LAN, WAN, the tunnel's own) */
		if (in_list(from, "vpn")) {
			for (i = 0; i < nvpn; i++) {
				fprintf(nat, "-A DOCKER-DNAT -i %s -m addrtype --dst-type LOCAL -p %s --dport %d %s -j DNAT --to-destination %s:%d\n",
				        vpn[i].name, pt->proto, pt->hport, s, c->ip, pt->cport);
				any = 1;
			}
		}
	}

	/*
	 * The router itself may always use a published port, whatever is ticked:
	 * e.g. dnsmasq forwarding to a DNS container that no LAN may reach directly.
	 * Its connections leave through OUTPUT, never FORWARD, so no DOCKER-FWD rule.
	 */
	fprintf(nat, "-A DOCKER-OUT -m addrtype --dst-type LOCAL -p %s --dport %d -j DNAT --to-destination %s:%d\n",
	        pt->proto, pt->hport, c->ip, pt->cport);

	if (any)
		fprintf(flt, "-A DOCKER-FWD -d %s -p %s --dport %d -m conntrack --ctstate DNAT -j ACCEPT\n",
		        c->ip, pt->proto, pt->cport);

	return any;
}

/* both Compose containers of one stack */
static int same_stack(const struct ctr *a, const struct ctr *b)
{
	const char *sa = strchr(a->key, '/'), *sb = strchr(b->key, '/');

	return sa && sb && (sa - a->key == sb - b->key) && (strncmp(a->key, b->key, sa - a->key) == 0);
}

/*
 * Containers to published port PT of container c[ci] through any of the
 * router's addresses (http://192.168.1.1:3000 from inside a container): the
 * container itself and the rest of its stack always, others only with
 * "router". The DNAT rules are the gate; DOCKER-FWD lets through what they
 * let in. firewall.c masquerades it, so the replies come back this way.
 */
static void write_hairpin(FILE *nat, FILE *flt, const struct ctr *c, int nc, int ci, const struct port *pt,
                          const char *pool, const char *bip)
{
	int i, any = 0;

	for (i = 0; i < nc; i++) {
		if (c[i].host || !c[i].ip[0])
			continue;
		if (i != ci && !same_stack(&c[i], &c[ci]) && !c[i].router)
			continue;
		fprintf(nat, "-A DOCKER-DNAT -s %s -m addrtype --dst-type LOCAL -p %s --dport %d -j DNAT --to-destination %s:%d\n",
		        c[i].ip, pt->proto, pt->hport, c[ci].ip, pt->cport);
		any = 1;
	}

	if (any)
		fprintf(flt, "-A DOCKER-FWD -s %s -d %s -p %s --dport %d -m conntrack --ctstate DNAT -j ACCEPT\n"
		             "-A DOCKER-FWD -s %s -d %s -p %s --dport %d -m conntrack --ctstate DNAT -j ACCEPT\n",
		        pool, c[ci].ip, pt->proto, pt->cport, bip, c[ci].ip, pt->proto, pt->cport);
}

static int write_rules(void)
{
	struct ctr *c;
	struct rule *ex, *ac;
	struct iface wan[WAN_IFACES_MAX], lan[BRIDGE_COUNT], vpn[VPN_IFACES_MAX];
	char pool[24], bip[24], def_from[64], def_lans[64], buf[64], srcs[SRC_MAX][20];
	const struct rule *r;
	int nc, nex, nac, nwan, nlan, nvpn, ns, i, j, k, m, def_inet;
	FILE *nat = NULL, *flt = NULL, *out = NULL;
	char natbuf[] = DS "/fw.nat.XXXXXX", fltbuf[] = DS "/fw.flt.XXXXXX";
	int fd, ch, ok = 0;

	c = calloc(CTR_MAX, sizeof(*c));
	ex = calloc(LIST_MAX, sizeof(*ex));
	ac = calloc(LIST_MAX, sizeof(*ac));
	if (!c || !ex || !ac)
		goto out;

	nc = read_containers(c, CTR_MAX);
	nex = read_expose(ex, LIST_MAX);
	nac = read_access(ac, LIST_MAX);
	nwan = read_wans(wan, WAN_IFACES_MAX);
	nlan = read_lans(lan, BRIDGE_COUNT);
	nvpn = read_vpns(vpn, VPN_IFACES_MAX);
	docker_fw_addr(pool, sizeof(pool));
	docker_fw_bip(bip, sizeof(bip));

	strlcpy(def_from, nvram_safe_get("docker_expose_def"), sizeof(def_from));
	strlcpy(buf, nvram_safe_get("docker_access_def"), sizeof(buf));
	def_inet = (buf[0] == '1');
	strlcpy(def_lans, (strchr(buf, '<') ? strchr(buf, '<') + 1 : ""), sizeof(def_lans));

	/* nat and filter rules are built side by side, then joined into one file */
	if ((fd = mkstemp(natbuf)) < 0 || (nat = fdopen(fd, "w+")) == NULL)
		goto out;
	if ((fd = mkstemp(fltbuf)) < 0 || (flt = fdopen(fd, "w+")) == NULL)
		goto out;

	/* with --noflush, a ":CHAIN" line empties a chain that exists and creates
	 * one that does not (firewall not built yet, or built before Docker was on) */
	fprintf(nat, "*nat\n:DOCKER-DNAT - [0:0]\n:DOCKER-OUT - [0:0]\n");
	fprintf(flt, "*filter\n:DOCKER-FWD - [0:0]\n:DOCKER-IN - [0:0]\n"
	             "-A DOCKER-FWD -m state --state INVALID -j DROP\n");

	/* route_localnet is on for the container bridges (localnet_on()): never
	 * let them reach the router's 127.0.0.1-only services through it */
	fprintf(flt, "-A DOCKER-IN -d 127.0.0.0/8 ! -i lo -j DROP\n");

	/* containers may use the router's DNS (daemon.json points them at it) and NTP */
	fprintf(flt, "-A DOCKER-IN -s %s -p udp --dport 53 -j ACCEPT\n"
	             "-A DOCKER-IN -s %s -p tcp --dport 53 -j ACCEPT\n"
	             "-A DOCKER-IN -s %s -p udp --dport 123 -j ACCEPT\n"
	             "-A DOCKER-IN -s %s -p udp --dport 53 -j ACCEPT\n"
	             "-A DOCKER-IN -s %s -p tcp --dport 53 -j ACCEPT\n"
	             "-A DOCKER-IN -s %s -p udp --dport 123 -j ACCEPT\n",
	             pool, pool, pool, bip, bip, bip);

	/* what each container may reach: its rule, else the defaults */
	for (i = 0; i < nc; i++) {
		c[i].inet = def_inet;
		c[i].lans = def_lans;
		for (k = 0; k < nac; k++) {
			if (strcmp(ac[k].owner, c[i].key) == 0) {
				c[i].inet = ac[k].inet;
				c[i].lans = ac[k].from;
				break;
			}
		}
		c[i].router = in_list(c[i].lans, "router");
	}

	for (i = 0; i < nc; i++) {
		if (c[i].host) {
			/*
			 * Host network: the container's ports are the router's own. The LAN
			 * already reaches them (Tomato accepts all INPUT from LAN bridges);
			 * the WAN only where a rule says so. Outbound cannot be limited.
			 */
			for (j = 0; j < nex; j++) {
				r = &ex[j];
				if (strcmp(r->owner, c[i].key) != 0 || !in_list(r->from, "wan"))
					continue;
				ns = split_src(r->src, srcs, SRC_MAX);
				if (r->src[0] && ns == 0)
					continue; /* Only from with no valid entry: nobody */
				for (m = 0; m < (ns ? ns : 1); m++) {
					for (k = 0; k < nwan; k++)
						fprintf(flt, "-A DOCKER-IN -i %s -p %s --dport %d %s%s -j ACCEPT\n",
						        wan[k].name, r->proto, r->hport, (ns ? "-s " : ""), (ns ? srcs[m] : ""));
				}
			}
			continue;
		}

		/* inbound, per published port */
		for (j = 0; j < c[i].nports; j++) {
			const char *from = def_from, *src = "";

			for (k = 0; k < nex; k++) {
				if (strcmp(ex[k].owner, c[i].key) == 0 && ex[k].hport == c[i].port[j].hport &&
				    strcmp(ex[k].proto, c[i].port[j].proto) == 0) {
					from = ex[k].from;
					src = ex[k].src;
					break;
				}
			}
			write_port(nat, flt, &c[i], &c[i].port[j], from, src, wan, nwan, lan, nlan, vpn, nvpn);
			write_hairpin(nat, flt, c, nc, i, &c[i].port[j], pool, bip);
		}

		/* outbound, per container */
		if (c[i].inet) {
			for (k = 0; k < nwan; k++)
				fprintf(flt, "-A DOCKER-FWD -s %s -o %s -j ACCEPT\n", c[i].ip, wan[k].name);
		}
		for (k = 0; k < nlan; k++) {
			if (in_list(c[i].lans, lan[k].name))
				fprintf(flt, "-A DOCKER-FWD -s %s -o %s -j ACCEPT\n", c[i].ip, lan[k].name);
		}
		/* the router itself: all of it, not only DNS and NTP */
		if (c[i].router)
			fprintf(flt, "-A DOCKER-IN -s %s -j ACCEPT\n", c[i].ip);
	}

	fprintf(nat, "COMMIT\n");
	fprintf(flt, "COMMIT\n");

	if ((out = fopen(DS_FW, "w")) == NULL)
		goto out;
	rewind(nat);
	while ((ch = fgetc(nat)) != EOF)
		fputc(ch, out);
	rewind(flt);
	while ((ch = fgetc(flt)) != EOF)
		fputc(ch, out);
	ok = (fclose(out) == 0);

out:
	if (nat) {
		fclose(nat);
		unlink(natbuf);
	}
	if (flt) {
		fclose(flt);
		unlink(fltbuf);
	}
	free(c);
	free(ex);
	free(ac);

	return ok;
}

/* ---------------------------------------------------- asking dockerd */

/* run ARGV with stdout to PATH, at most QUERY_WAIT seconds */
static int run_to_file(char *const argv[], const char *path)
{
	char redir[128];
	time_t deadline = time(NULL) + QUERY_WAIT;
	pid_t pid, w;
	int st;

	snprintf(redir, sizeof(redir), ">%s", path);
	if (_eval(argv, redir, 0, &pid) != 0)
		return 0;

	for (;;) {
		w = waitpid(pid, &st, WNOHANG);
		if (w == pid)
			return WIFEXITED(st) && WEXITSTATUS(st) == 0;
		if (w < 0 && errno != EINTR)
			return 0;
		if (time(NULL) >= deadline)
			break;
		usleep(100 * 1000);
	}

	kill(-pid, SIGKILL);
	waitpid(pid, &st, 0);
	logmsg(LOG_WARNING, "docker: %s %s did not answer in %d s", argv[0], argv[1], QUERY_WAIT);

	return 0;
}

/* refresh DS_CONTAINERS from dockerd (Docker worker only) */
static int refresh_containers(void)
{
	char ids[CTR_MAX][72];
	char *argv[CTR_MAX + 6];
	char line[128];
	char tmp[] = DS "/containers.new";
	char idfile[] = DS "/containers.ids";
	char *ps[] = { "docker", "ps", "-q", "--no-trunc", NULL };
	FILE *fp;
	int n = 0, i;

	if (!run_to_file(ps, idfile))
		return 0;

	if ((fp = fopen(idfile, "r")) != NULL) {
		while (n < CTR_MAX && fgets(line, sizeof(line), fp)) {
			line[strcspn(line, "\r\n")] = 0;
			if (strspn(line, "0123456789abcdef") == strlen(line) && strlen(line) >= 12 && strlen(line) < sizeof(ids[0]))
				strlcpy(ids[n++], line, sizeof(ids[0]));
		}
		fclose(fp);
	}
	unlink(idfile);

	if (n == 0) {
		f_write_string(tmp, "", 0, 0644);
	}
	else {
		argv[0] = "docker";
		argv[1] = "inspect";
		argv[2] = "--format";
		argv[3] = (char *)inspect_format;
		for (i = 0; i < n; i++)
			argv[4 + i] = ids[i];
		argv[4 + n] = NULL;

		/* a container may stop between ps and inspect: inspect then fails as a whole, try once more later */
		if (!run_to_file(argv, tmp)) {
			unlink(tmp);
			return 0;
		}
	}

	return rename(tmp, DS_CONTAINERS) == 0;
}

/*
 * Run ARGV and wait for it alone. Not eval(): a synchronous _eval() ends with
 * chld_reap(), a waitpid(-1) that would also take the Docker worker's finished
 * compose jobs, which the worker then never sees end. Returns the exit code, or -1.
 */
static int run_wait(char *const argv[])
{
	void (*chld)(int);
	pid_t pid, w;
	int st = 0;

	/* whatever the caller does with SIGCHLD (ignored, or a reaping handler), keep the child to wait for */
	chld = signal(SIGCHLD, SIG_DFL);
	if (_eval(argv, NULL, 0, &pid) != 0) {
		signal(SIGCHLD, chld);
		return -1;
	}
	while ((w = waitpid(pid, &st, 0)) < 0 && errno == EINTR)
		;
	signal(SIGCHLD, chld);

	if (w != pid)
		return -1;

	return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/*
 * Refill the Docker chains. REFRESH: ask dockerd for the containers first
 * (the Docker worker); otherwise use the last list (start_firewall()).
 * Returns 0 if the container list could not be read, so the worker tries again.
 */
/*
 * The router's own connections to 127.0.0.1:<published port> are DNATed out
 * through a container bridge with 127.0.0.1 still as their source (firewall.c
 * masquerades them there); the kernel lets such packets leave an interface
 * only with route_localnet on. Stacks' bridges come and go with them, so this
 * is done again on every refill.
 */
static void localnet_on(void)
{
	char path[96];
	DIR *d;
	struct dirent *de;

	if ((d = opendir("/sys/class/net")) == NULL)
		return;
	while ((de = readdir(d)) != NULL) {
		if ((strncmp(de->d_name, "br-", 3) != 0) && (strcmp(de->d_name, "docker0") != 0))
			continue;
		snprintf(path, sizeof(path), "/proc/sys/net/ipv4/conf/%s/route_localnet", de->d_name);
		f_write_string(path, "1", 0, 0);
	}
	closedir(d);
}

int docker_fw_apply(int refresh)
{
	int ok = 1;

	if (refresh)
		ok = refresh_containers();

	localnet_on();

	if (!write_rules()) {
		logmsg(LOG_ERR, "docker: cannot write %s", DS_FW);
		return ok;
	}

	simple_lock("firewall");
	if (run_wait((char *[]){ "iptables-restore", "--noflush", DS_FW, NULL }) != 0)
		logmsg(LOG_ERR, "docker: iptables-restore of %s failed", DS_FW);
	simple_unlock("firewall");

	return ok;
}

/* dockerd is gone: no container rules (and no stale list for the next firewall restart) */
void docker_fw_clear(void)
{
	unlink(DS_CONTAINERS);
	if (nvram_get_int("docker_enable"))
		docker_fw_apply(0);
}

#endif /* TCONFIG_DOCKER */
