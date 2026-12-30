/*
 * Router rc control script
 *
 * Copyright 2005, Broadcom Corporation
 * All Rights Reserved.
 *
 * THIS SOFTWARE IS OFFERED "AS IS", AND BROADCOM GRANTS NO WARRANTIES OF ANY
 * KIND, EXPRESS OR IMPLIED, BY STATUTE, COMMUNICATION OR OTHERWISE. BROADCOM
 * SPECIFICALLY DISCLAIMS ANY IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS
 * FOR A SPECIFIC PURPOSE OR NONINFRINGEMENT CONCERNING THIS SOFTWARE.
 *
 * $Id: rc.h,v 1.39 2005/03/29 02:00:06 honor Exp $
 *
 * Fixes/updates (C) 2018 - 2026 pedro
 * https://freshtomato.org/
 *
 */


#ifndef __RC_H__
#define __RC_H__

#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <ctype.h>
#include <string.h>
#include <signal.h>
#include <syslog.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <net/if.h>
#include <arpa/inet.h>
#include <sys/sysinfo.h>
#include <time.h>
#include <dirent.h>
#ifdef TOMATO64
#include <sys/stat.h>
#endif /* TOMATO64 */

#include <bcmnvram.h>
#include <shutils.h>
#include <shared.h>

#include <tomato_profile.h>
#include <tomato_config.h>

// #define DEBUG_IPTFILE
// #define DEBUG_RCTEST
// #define DEBUG_NOISY

#define MOUNT_ROOT	"/tmp/mnt"
#define PROC_SCSI_ROOT	"/proc/scsi"
#define USB_STORAGE	"usb-storage"

#define BOOT		0
#define REDIAL		1
#define CONNECTING	2

#define PPPOEWAN(n)	((n) - 1)

/* see init.c - used for /proc/sys/vm/min_free_kbytes */
#define TOMATO_RAM_HIGH_END	(200 * 1024)
#define TOMATO_RAM_MID_END	(100 * 1024)
#define TOMATO_RAM_LOW_END	(50 * 1024)
#ifndef TCONFIG_BCMARM
#define TOMATO_RAM_VLOW_END	(25 * 1024)
#endif

/* see init.c - used for tune_smp_affinity */
#if defined(TCONFIG_BCMSMP) && defined(TCONFIG_USB)
#define TOMATO_CPU0	"1" /* assign CPU 0 */
#define TOMATO_CPU1	"2" /* assign CPU 1 */
#define TOMATO_CPUX	"3" /* assign CPU 1 and 2 */
#endif

typedef enum { IPT_TABLE_NAT, IPT_TABLE_FILTER, IPT_TABLE_MANGLE } ipt_table_t;

#define IFUP (IFF_UP | IFF_RUNNING | IFF_BROADCAST | IFF_MULTICAST)

#define IPT_V4			0x01
#define IPT_V6			0x02
#define IPT_ANY_AF		(IPT_V4 | IPT_V6)
#define IPT_AF_IS_EMPTY(f)	((f & IPT_ANY_AF) == 0)

#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
/* wireguard max count */
#define WG_INTERFACE_MAX	3
/* OpenVPN clients/servers count */
#ifdef TOMATO64
#define OVPN_SERVER_MAX		4
#else
#define OVPN_SERVER_MAX		2
#endif /* TOMATO64 */
#if defined(TCONFIG_BCMARM)
#define OVPN_CLIENT_MAX		3
#else
#define OVPN_CLIENT_MAX		2
#endif
#define OVPN_DIR		"/etc/openvpn"
#define OVPN_DNS_DIR		OVPN_DIR"/dns"
#define OVPN_FW_DIR		OVPN_DIR"/fw"
#define OVPN_DEL_SCRIPT		"clear-fw-tmp.sh"
#define OVPN_DIR_DEL_SCRIPT	OVPN_FW_DIR"/"OVPN_DEL_SCRIPT
#define WG_DIR			"/etc/wireguard"
#define WG_DNS_DIR		WG_DIR"/dns"
#define WG_SCRIPTS_DIR		WG_DIR"/scripts"
#define WG_KEYS_DIR		WG_DIR"/keys"
#define WG_FW_DIR		WG_DIR"/fw"
#define WG_DEL_SCRIPT		"clear-fw-tmp.sh"
#define WG_DIR_DEL_SCRIPT	WG_FW_DIR"/"WG_DEL_SCRIPT

/* OpenVPN/wireguard routing policy modes (rgw/rgwr) */
enum {
	VPN_RGW_NONE = 0,
	VPN_RGW_ALL,
	VPN_RGW_POLICY,
	VPN_RGW_POLICY_STRICT
};
#endif /* TCONFIG_OPENVPN || TCONFIG_WIREGUARD */

const char *chain_in_drop;
const char *chain_in_accept;
const char *chain_out_drop;
const char *chain_out_accept;
const char *chain_out_reject;

#if !defined(TOMATO64) || defined(TOMATO64_BCM53XX)
static inline int is_wet(int idx, int unit, int subunit, void *param)
{
	return nvram_match(wl_nvname("mode", unit, subunit), "wet");
}

#ifdef TCONFIG_BCMWL6
static inline int is_psta(int idx, int unit, int subunit, void *param)
{
	return nvram_match(wl_nvname("mode", unit, subunit), "psta");
}
#endif /* TCONFIG_BCMWL6 */
#endif /* !TOMATO64 || TOMATO64_BCM53XX */

/* rc.c */
typedef void (*_tf_ipt_write)(const char *format, ... );
typedef void (*_tf_ip6t_write)(const char *format, ... );
extern int is_sta(int idx, int unit, int subunit, void *param);
extern void chains_log_detection(void);
extern void fix_chain_in_drop(void);
extern int env2nv(char *env, char *nv);
extern int serialize_restart(char *service, int start);
extern void run_del_firewall_script(const char *infile, char *outfile);
#if defined(TCONFIG_OPENVPN) || defined(TCONFIG_WIREGUARD)
#ifdef TCONFIG_IPV6
extern void kill_switch(_tf_ipt_write ipt_write, _tf_ip6t_write ip6t_write);
#else
extern void kill_switch(_tf_ipt_write ipt_write);
#endif
extern void run_vpn_firewall_scripts(const char *kind);
extern void kill_switch_discard_staged(void);
extern void kill_switch_commit(int restore_ok);
extern void kill_switch_activate(void);
#endif

/* init.c */
extern int init_main(int argc, char *argv[]);
extern int reboothalt_main(int argc, char *argv[]);
#ifdef TOMATO64
extern int fastreboot_main(int argc, char *argv[]);
#endif /* TOMATO64 */
extern int console_main(int argc, char *argv[]);

/* interface.c */
extern int _ifconfig(const char *name, int flags, const char *addr, const char *netmask, const char *dstaddr, int mtu);
static inline int ifconfig(const char *name, int flags, const char *addr, const char *netmask)
{
	return _ifconfig(name, flags, addr, netmask, NULL, 0);
}
extern int route_add(char *name, int metric, char *dst, char *gateway, char *genmask);
extern int route_error_retryable(int err);
extern int route_del(char *name, int metric, char *dst, char *gateway, char *genmask);
extern void config_loopback(void);
extern void start_vlan(void);
extern void stop_vlan(void);
extern int config_vlan(void);
#ifdef TCONFIG_IPV6
extern int _ipv6_route_add(const char *name, int metric, const char *dst, const char *gateway, int flags);
extern int ipv6_route_add(const char *name, int metric, const char *dst, const char *gateway);
extern int ipv6_route_del(const char *name, int metric, const char *dst, const char *gateway);
extern int ipv6_mapaddr4(struct in6_addr *addr6, int ip6len, struct in_addr *addr4, int ip4mask);
#endif

/* listen.c */
extern int listen_main(int argc, char **argv);

/* ppp.c */
extern int ipup_main(int argc, char **argv);
extern int ipdown_main(int argc, char **argv);
extern int ippreup_main(int argc, char **argv);
extern int pppevent_main(int argc, char **argv);
#ifdef TCONFIG_IPV6
extern int ip6up_main(int argc, char **argv);
extern int ip6down_main(int argc, char **argv);
#endif

/* redial.c */
extern void start_redial(char *prefix);
extern void stop_redial(char *prefix);
extern int redial_main(int argc, char **argv);
extern int wanlink_main(int argc, char **argv);
extern void start_wanlink(char *prefix);
extern void stop_wanlink(char *prefix);

/* wan.c */
extern void start_pptp(char *prefix);
extern void stop_pptp(char *prefix);
extern void start_pppoe(int, char *prefix);
extern void stop_pppoe(char *prefix);
extern void start_l2tp(char *prefix);
extern void stop_l2tp(char *prefix);
extern void store_wan_if_to_nvram(char *prefix);
extern void start_wan_if(char *prefix);
extern void start_wan(void);
extern void start_wan_done(char *ifname,char *prefix);
extern void start_wanall_done(void);
extern char *wan_gateway(char *prefix);
#ifdef TCONFIG_IPV6
extern void start_wan6(const char *wan_ifname);
extern void stop_wan6(void);
#endif
extern void stop_wan_if(char *prefix);
extern void stop_wan(void);
extern void force_to_dial(char *prefix);
extern void do_wan_routes(char *ifname, int metric, int add, char *prefix);
extern void preset_wan(char *ifname, char *gw, char *netmask, char *prefix);

/* mwan.c */
extern int get_sta_wan_prefix(char *sPrefix, const size_t buf_sz);
extern void get_wan_info(char *sPrefix);
extern void mwan_table_add(char *sPrefix);
extern void mwan_table_del(char *sPrefix);
extern void mwan_dns_rules_refresh(void);
extern void mwan_load_balance(void);
#ifdef TCONFIG_DDNS
extern int mwan_active_unit(void);
#endif
extern int mwan_route_main(int argc, char **argv);
extern void mwan_state_files(void);
#ifdef TCONFIG_PPTPD
extern void get_cidr(char *ipaddr, char *netmask, char *cidr, const size_t buf_sz);
#endif

/* pbr.c */
extern void ipt_routerpolicy(void);
extern void mwan_pbr_update(int wan_unit, int up);

/* network.c */
extern void set_host_domain_name(void);
extern void set_et_qos_mode(void);
extern void start_lan(void);
extern void stop_lan(void);
extern void hotplug_net(void);
extern void do_static_routes(int add);
#ifdef TOMATO64
extern void start_wifi(void);
extern void stop_wifi(void);
extern void reload_wifi(void);
extern void wifi_bridge_forward(_tf_ipt_write table_writer);
extern void wifi_bridge_input(_tf_ipt_write table_writer);
#endif /* TOMATO64 */
#if !defined(TOMATO64) || defined(TOMATO64_BCM53XX)
extern int radio_main(int argc, char *argv[]);
extern int wldist_main(int argc, char *argv[]);
extern void stop_wireless(void);
extern void start_wireless(void);
extern void restart_wireless(void);
extern void start_wl(void);
extern int disabled_wl_vif(int idx, int unit, int subunit, void *param);
#ifdef TCONFIG_BCMARM
extern int enabled_wl_vif(int idx, int unit, int subunit, void *param);
#endif /* TCONFIG_BCMARM */
extern void unload_wl(void);
extern void load_wl(void);
#endif /* !TOMATO64 || TOMATO64_BCM53XX */
#ifdef TCONFIG_IPV6
extern void enable_ipv6(int enable);
extern void accept_ra(const char *ifname);
extern void accept_ra_reset(const char *ifname);
extern void ipv6_forward(const char *ifname, int enable);
extern void ndp_proxy(const char *ifname, int enable);
#else
#define enable_ipv6(enable) do {} while (0)
#define accept_ra(ifname) do {} while (0)
#define accept_ra_reset(ifname) do {} while (0)
#define ipv6_forward(ifname, enable) do {} while (0)
#define ndp_proxy(ifname, enable) do {} while (0)
#endif /* TCONFIG_IPV6 */

/* dhcpc.c */
#ifdef TOMATO64
extern int dhcpc_carrier_main(int argc, char **argv);
#endif /* TOMATO64 */
extern int dhcpc_event_main(int argc, char **argv);
extern int dhcpc_release_main(int argc, char **argv);
extern int dhcpc_renew_main(int argc, char **argv);
extern int dhcpc_lan_main(int argc, char **argv);
extern void start_dhcpc(char *prefix);
extern void stop_dhcpc(char *prefix);
extern void start_dhcpc_lan(void);
extern void stop_dhcpc_lan(void);
extern void do_connect_file(unsigned int renew, char *prefix);
#ifdef TCONFIG_IPV6
extern int dhcp6c_state_main(int argc, char **argv);
extern void start_dhcp6c(void);
extern void stop_dhcp6c(void);
#endif

/* services.c */
extern void start_cron(void);
extern void stop_cron(void);
#ifdef TCONFIG_FANCTRL
extern void start_phy_tempsense(void);
extern void stop_phy_tempsense(void);
#endif
#ifdef TCONFIG_ADBLOCK
extern void start_adblock(int update);
extern void stop_adblock(void);
#endif
#ifdef TOMATO64
extern void start_zram(void);
extern void stop_zram(void);
extern void start_cpufreq(void);
extern void stop_cpufreq(void);
#ifdef TOMATO64_HAS_FAN
extern void start_fan(void);
extern void stop_fan(void);
#endif /* TOMATO64_HAS_FAN */
#ifdef TOMATO64_HAS_BRIDGER
/* bridger.c */
extern void start_bridger(void);
extern void stop_bridger(void);
#endif /* TOMATO64_HAS_BRIDGER */
/* bonding.c */
extern void start_bonding(void);
extern void stop_bonding(void);
extern int is_bond(const char *ifname);

/* wan_bridge.c */
extern int is_wan_bridge(const char *ifname);
extern int wan_ports(const char *s, char *out, size_t size);
extern const char *wan_port_ifname(char *prefix, const char *ifnameX, char *buf, size_t size);
extern void start_wan_bridge(char *prefix, const char *ifname);
extern void stop_wan_bridge(const char *ifname);
extern void set_wan_bridge_mtu(char *prefix, const char *ifname, int mtu);
#ifdef TOMATO64_HAS_MT7996APP
/* mt7996app.c */
extern void start_mt7996app(void);
extern void stop_mt7996app(void);
#endif /* TOMATO64_HAS_MT7996APP */
#ifdef TCONFIG_DOCKER
/* docker.c */
extern void start_docker(void);
extern void stop_docker(void);
extern void docker_signal(const char *what);
extern void docker_storage_leaving(const char *mnt_dir);
extern int dockerctl_main(int argc, char *argv[]);
/* docker_fw.c */
extern void docker_fw_addr(char *out, size_t len);
extern void docker_fw_bip(char *out, size_t len);
extern int docker_fw_apply(int refresh);
extern void docker_fw_clear(void);
#endif /* TCONFIG_DOCKER */
#endif
#ifdef TCONFIG_ZEBRA
extern void start_zebra(void);
extern void stop_zebra(void);
#endif
#ifdef TCONFIG_UPNP
extern void start_upnp(void);
extern void stop_upnp(void);
#endif /* TCONFIG_UPNP */
extern void start_syslog(void);
extern void stop_syslog(void);
extern void start_igmp_proxy(void);
extern void stop_igmp_proxy(void);
extern void start_udpxy(void);
extern void stop_udpxy(void);
extern void start_httpd(void);
extern void stop_httpd(void);
extern void dns_to_resolv(void);
#ifdef TCONFIG_CTRLD
extern void start_ctrld(void);
extern void stop_ctrld(void);
#endif
#ifdef TCONFIG_STUBBY
extern void start_stubby(void);
extern void stop_stubby(void);
#endif
#ifdef TCONFIG_DNSCRYPT
extern void start_dnscrypt(void);
extern void stop_dnscrypt(void);
#endif
extern void set_tz(void);
extern void start_ntpd(void);
extern void stop_ntpd(void);
extern int ntpd_synced_main(int argc, char *argv[]);
extern int ntpd_restart_main(int argc, char *argv[]);
extern void check_services(void);
extern void exec_service(void);
extern int service_main(int argc, char *argv[]);
extern void start_service(const char *name);
extern void stop_service(const char *name);
extern void restart_service(const char *name);
extern void start_services(void);
extern void stop_services(void);
#ifdef TCONFIG_USB
extern void restart_nas_services(int stop, int start);
#else
#define restart_nas_services(args...) do { } while(0)
#endif /* TCONFIG_USB */
extern void start_hotplug2(void);
extern void stop_hotplug2(void);
#ifdef TCONFIG_IPV6
extern void start_ipv6_tunnel(void);
extern void stop_ipv6_tunnel(void);
extern void start_6rd_tunnel(void);
extern void stop_6rd_tunnel(void);
extern void start_ipv6(void);
extern void stop_ipv6(void);
#endif /* TCONFIG_IPV6 */
#ifdef TCONFIG_BCMBSD
extern void start_bsd(void);
extern void stop_bsd(void);
#endif /* TCONFIG_BCMBSD */
#ifdef TCONFIG_MDNS
extern void start_mdns(void);
extern void stop_mdns(void);
#endif /* TCONFIG_MDNS */
extern void add_rstats_defaults(void);
extern void del_rstats_defaults(void);
extern void add_cstats_defaults(void);
extern void del_cstats_defaults(void);
#ifdef TCONFIG_FTP
extern void add_ftp_defaults(void);
extern void del_ftp_defaults(void);
#endif /* TCONFIG_FTP */
#ifdef TCONFIG_SNMP
extern void add_snmp_defaults(void);
extern void del_snmp_defaults(void);
#endif /* TCONFIG_SNMP */
#ifdef TCONFIG_UPNP
extern void add_upnp_defaults(void);
extern void del_upnp_defaults(void);
#endif /* TCONFIG_UPNP */
#ifdef TCONFIG_BCMBSD
extern void add_bsd_defaults(void);
extern void del_bsd_defaults(void);
#endif /* TCONFIG_BCMBSD */
extern void restart_firewall(void);

/* usb.c */
#ifdef TCONFIG_USB
extern void start_usb(void);
extern void stop_usb(void);
//extern void remove_usb_all_modules(void);
extern int dir_is_mountpoint(const char *root, const char *dir);
extern void hotplug_usb(void);
extern void remove_storage_main(int shutdn);
#else
#define start_usb(args...) do { } while(0)
#define stop_usb(args...) do { } while(0)
#define dir_is_mountpoint(args...) (0)
#define hotplug_usb(args...) do { } while(0)
#define remove_storage_main(args...) do { } while(0)
#endif /* TCONFIG_USB */

/* bcm53xx_board.c */
#ifdef TOMATO64_BCM53XX
extern int bcm53xx_board_dhd(void);
extern void bcm53xx_load_b43(void);
extern void bcm53xx_load_wl(void);
extern void bcm53xx_unload_wl(void);
extern void bcm53xx_board_defaults(void);
#endif /* TOMATO64_BCM53XX */

/* wnas.c */
#if !defined(TOMATO64) || defined(TOMATO64_BCM53XX)
extern int wds_enable(void);
extern int wl_security_on(void);
extern void start_nas(void);
extern void stop_nas(void);
extern void notify_nas(const char *ifname);
#endif /* !TOMATO64 || TOMATO64_BCM53XX */

/* firewall.c */
extern wanface_list_t wanfaces[MWAN_MAX];
extern char lanaddr[BRIDGE_COUNT][32];
extern char lanmask[BRIDGE_COUNT][32];
extern char lanface[BRIDGE_COUNT][IFNAMSIZ + 1];
#ifdef TCONFIG_IPV6
extern char wan6face[];
#endif
extern char lan_cclass[];
#ifndef TOMATO64
#ifdef TCONFIG_L7
extern char **layer7_in;
#endif
#endif /* TOMATO64 */
#ifdef TOMATO64
extern char **ndpi_in;
#endif /* TOMATO64 */
extern void enable_ip_forward(void);
extern int ipv6_enabled;
extern void ipt_write(const char *format, ...);
#ifdef TCONFIG_IPV6
extern void ip6t_write(const char *format, ...);
#define ip6t_source(s, src, categ, name) ipt_addr(src, 128, s, "src", IPT_V6, 0, categ, name)
#define ip46t_write(do_ipv6t, args...) do { ipt_write(args); if (do_ipv6t) ip6t_write(args); } while(0)
#define ip46t_flagged_write(do_ipv6t, do_ip46t, args...) do { if (do_ip46t & IPT_V4) ipt_write(args); if (do_ipv6t && (do_ip46t & IPT_V6)) ip6t_write(args); } while(0)
#else /* !TCONFIG_IPV6 */
#define ip46t_write(do_ipv6t, args...) do { ipt_write(args); } while(0)
#define ip46t_flagged_write(do_ipv6t, do_ip46t, args...) do { if (do_ip46t & IPT_V4) ipt_write(args); } while(0)
#endif /* TCONFIG_IPV6 */
extern void ipt_log_unresolved(const char *addr, const char *addrtype, const char *categ, const char *name);
extern int ipt_addr(char *addr, int maxlen, const char *s, const char *dir, int af, int strict, const char *categ, const char *name);
extern int ipt_dscp(const char *v, char *opt, const size_t buf_sz);
#ifndef TOMATO64
extern int ipt_ipp2p(const char *v, char *opt, const size_t buf_sz);
#ifdef TCONFIG_L7
extern int ipt_layer7(const char *v, char *opt, const size_t buf_sz);
#endif
#endif /* TOMATO64 */
#ifdef TOMATO64
extern int ipt_ndpi(const char *v, char *opt, const size_t buf_sz);
extern int ipt_ndpi_host(const char *v, char *opt, const size_t buf_sz);
extern int ipt_ndpi_inprogress(const char *v, char *opt, const size_t buf_sz);
#endif /* TOMATO64 */
#define ipt_source_strict(s, src, categ, name) ipt_addr(src, 64, s, "src", IPT_V4, 1, categ, name)
#define ipt_source(s, src, categ, name) ipt_addr(src, 64, s, "src", IPT_V4, 0, categ, name)
extern int start_firewall(void);
extern int stop_firewall(void);
#ifdef DEBUG_IPTFILE
extern void create_test_iptfile(void);
#endif
extern void allow_fastnat(const char *service, int allow);
extern void try_enabling_fastnat(void);

/* forward.c */
extern void ipt_forward(ipt_table_t table);
extern void ipt_triggered(ipt_table_t table);
#ifdef TCONFIG_IPV6
extern void ip6t_forward(void);
#endif

/* restrict.c */
extern int rcheck_main(int argc, char *argv[]);
extern void ipt_restrictions(void);
extern void sched_restrictions(void);

/* qos.c */
extern void ipt_qos(void);
extern void start_qos(char *prefix);
extern void stop_qos(char *prefix);

/* cifs.c */
#ifdef TCONFIG_CIFS
extern void start_cifs(void);
extern void stop_cifs(void);
extern int mount_cifs_main(int argc, char *argv[]);
#else
static inline void start_cifs(void) { };
static inline void stop_cifs(void) { };
#endif

/* jffs2.c */
#ifdef TCONFIG_JFFS2
extern void init_jffs2(void);
extern void start_jffs2(void);
extern void stop_jffs2(void);
#else
static inline void init_jffs2(void) { };
static inline void start_jffs2(void) { };
static inline void stop_jffs2(void) { };
#endif

/* ddns.c */
#ifdef TCONFIG_DDNS
extern void ddns_wan_changed(void);
extern void start_ddns(void);
extern void stop_ddns(void);
extern int ddns_update_main(int argc, char **argv);
#else
static inline void start_ddns(void) { };
static inline void stop_ddns(void) { };
#endif

/* misc.c */
extern int lan_ifname_for_ipv4(const char *ip, char *ifname, size_t len);
extern void usage_exit(const char *cmd, const char *help) __attribute__ ((noreturn));
#define modprobe(mod, args...) ({ char *argv[] = { "modprobe", "-s", mod, ## args, NULL }; _eval(argv, NULL, 0, NULL); })
extern int modprobe_r(const char *mod);
#define xstart(args...)	_xstart(args, NULL)
extern int _xstart(const char *cmd, ...);
extern void run_nvscript(const char *nv, const char *arg1, int wtime);
extern void run_userfile (char *folder, char *extension, const char *arg1, int wtime);
extern void setup_conntrack(void);
extern void remove_conntrack(void);
extern int host_addr_info(const char *name, int af, struct sockaddr_storage *buf);
extern int host_addrtypes(const char *name, int af);
extern void inc_mac(char *mac, int plus, const size_t buf_sz);
extern void set_mac(const char *ifname, const char *nvname, int plus);
extern const char *default_wanif(void);
extern void simple_unlock(const char *name);
extern void simple_lock(const char *name);
extern int mkdir_if_none(const char *path);
extern long fappend(FILE *out, const char *fname);
extern long fappend_file(const char *path, const char *fname);

/* telssh.c */
extern void create_passwd(void);
extern void start_sshd(void);
extern void stop_sshd(void);
extern void start_telnetd(void);
extern void stop_telnetd(void);

/* mtd.c */
extern int mtd_erase(const char *mtdname);
extern int mtd_unlock(const char *mtdname);
#ifdef TCONFIG_BCMARM
extern int mtd_erase_old(const char *mtdname);
extern int mtd_write_main_old(int argc, char *argv[]);
extern int mtd_unlock_erase_main_old(int argc, char *argv[]);
extern int mtd_write(const char *path, const char *mtd);
extern int mtd_check_image(const char *path, const char *mtd);
#else
extern int mtd_write_main(int argc, char *argv[]);
extern int mtd_unlock_erase_main(int argc, char *argv[]);
#endif

/* buttons.c */
extern int buttons_main(int argc, char *argv[]);

#ifdef TCONFIG_RTNPLUS
/* blink.c */
extern int blink_main(int argc, char *argv[]);

/* blink_br.c */
extern int blink_br_main(int argc, char *argv[]);
#endif

/* phy_tempsense.c */
#ifdef TCONFIG_FANCTRL
extern int phy_tempsense_main(int argc, char *argv[]);
#endif

/* led.c */
extern int led_main(int argc, char *argv[]);

/* gpio.c */
extern int gpio_main(int argc, char *argv[]);

/* sched.c */
extern int sched_main(int argc, char *argv[]);
extern void start_sched(void);
extern void stop_sched(void);

/* pptp_client.c */
#ifdef TCONFIG_PPTPD
#define PPTPC_TABLE_ID 5
#define PPTPC_TABLE_NAME "PPTP"
extern void start_pptpc(void);
extern void stop_pptpc(void);
extern void start_pptpc_eas(void);
extern void stop_pptpc_eas(void);
extern int write_pptpc_resolv(FILE*);
extern int pptpc_ipup_main(int argc, char **argv);
extern int pptpc_ipdown_main(int argc, char **argv);
extern void pptpc_firewall(const char *table, const char *opt, _tf_ipt_write table_writer);
#else
static inline void start_pptpc_eas(void) {};
static inline void stop_pptpc_eas(void) {};
#define write_pptpc_resolv(f) (0)
#endif

/* nvram */
extern int nvram_file2nvram(const char *name, const char *filename);
extern int nvram_nvram2file(const char *name, const char *filename);

/* transmission.c */
#ifdef TCONFIG_BT
extern void start_bittorrent(int force);
extern void stop_bittorrent(void);
extern void run_bt_firewall_script(void);
#endif

/* nfs.c */
#ifdef TCONFIG_NFS
extern void start_nfs(void);
extern void stop_nfs(void);
#endif

/* snmp.c */
#ifdef TCONFIG_SNMP
extern void start_snmp(void);
extern void stop_snmp(void);
#endif

/* tor.c */
#ifdef TCONFIG_TOR
extern int tor_runtime_enabled(void);
extern void tor_runtime_set(int enabled);
extern int tor_newnym(void);
extern void start_tor(int force);
extern void stop_tor(void);
#endif

/* apcupsd.c */
#ifdef TCONFIG_UPS
extern void start_ups(void);
extern void stop_ups(void);
#endif

/* pptpd.c */
#ifdef TCONFIG_PPTPD
extern void start_pptpd(int force);
extern void stop_pptpd(void);
extern void write_pptpd_dnsmasq_config(FILE* f);
extern void run_pptpd_firewall_script(void);
#endif

/* openvpn.c */
#ifdef TCONFIG_OPENVPN
extern void start_ovpn_client(int clientNum);
extern void stop_ovpn_client(int clientNum);
extern void start_ovpn_server(int serverNum);
extern void stop_ovpn_server(int serverNum);
extern void start_ovpn_eas(void);
//extern void stop_ovpn_eas(void);
extern void stop_ovpn_all(void);
extern void run_ovpn_firewall_scripts(void);
extern void write_ovpn_dnsmasq_config(FILE*);
extern int write_ovpn_resolv(FILE*);
#endif

/* format.c */
#ifdef TOMATO64
extern void nvram_format_compat(void);
#endif /* TOMATO64 */

/* wireguard.c */
#ifdef TCONFIG_WIREGUARD
#define WG_KEY_LEN 32
#define WG_KEY_LEN_BASE64 ((((WG_KEY_LEN) + 2) / 3) * 4 + 1)
extern void start_wg_eas(void);
//extern void stop_wg_eas(void);
extern void stop_wg_all(void);
extern void start_wireguard(int unit);
extern void stop_wireguard(int unit);
extern void run_wg_firewall_scripts(void);
extern void write_wg_dnsmasq_config(FILE* f);
#endif

/* tinc.c */
#ifdef TCONFIG_TINC
extern void start_tinc(int force);
extern void stop_tinc(void);
extern void run_tinc_firewall_script(void);
#endif

/* bwlimit.c */
extern void ipt_bwlimit(int chain);
extern void start_bwlimit(void);
extern void stop_bwlimit(void);

#ifdef TOMATO64
/* quotas.c
 * Every one of these has a no-op stub for builds without TCONFIG_QUOTAS, so the
 * call sites stay unconditional - see the foot of quotas.c. Anything without a
 * stub is static in quotas.c and belongs there; do not add a declaration here
 * without adding the stub too, or a quotas-off build fails at link time. */
extern void ipt_quotas(void);
extern void quotas_pre_restore(void);
extern void start_quotas(void);
extern void stop_quotas(void);
extern void quota_set_kernel_tz(void);
extern int quota_tick_main(int argc, char *argv[]);
#endif /* TOMATO64 */

/* arpbind.c */
extern void start_arpbind(void);
extern void stop_arpbind(void);

/* arpreq.c */
#ifdef TCONFIG_BCMWL6
extern int send_arpreq(void);
#endif /* TCONFIG_BCMWL6 */

/* mmc.c */
#ifdef TCONFIG_SDHC
extern void start_mmc(void);
extern void stop_mmc(void);
#endif

/* nocat.c */
#ifdef TCONFIG_NOCAT
extern void start_nocat(void);
extern void stop_nocat(void);
#endif

/* nginx.c */
#ifdef TCONFIG_NGINX
extern void nginx_write(const char *format, ...);
extern void start_nginx(int force);
extern void stop_nginx(void);
extern void run_nginx_firewall_script(void);

/* mysql.c */
extern void start_mysql(int force);
extern void stop_mysql(void);
#endif /* TCONFIG_NGINX */

/* tomatoanon.c */
extern void start_tomatoanon(void);
extern void stop_tomatoanon(void);

/* roamast.c */
#ifdef TCONFIG_ROAM
extern void start_roamast(void);
extern void stop_roamast(void);
extern int roam_assistant_main(int argc, char *argv[]);
#endif

/* samba.c */
#ifdef TCONFIG_SAMBASRV
extern void start_samba(int force);
extern void stop_samba(void);
#endif /* TCONFIG_SAMBASRV */

/* ftpd.c */
#ifdef TCONFIG_FTP
extern void start_ftpd(int force);
extern void stop_ftpd(void);
extern void run_ftpd_firewall_script(void);
#endif

/* dnsmasq.c */
extern void start_dnsmasq(void);
extern void stop_dnsmasq(void);
extern void reload_dnsmasq(void);
extern void clear_resolv(void);
extern const char dmhosts[];
extern const char dmresolv[];
extern const char dmipset[];
extern pid_t pid_dnsmasq;
#ifdef TCONFIG_CTRLD
extern pid_t pid_ctrld;
#endif

#endif /* __RC_H__ */
