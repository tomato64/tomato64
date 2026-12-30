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
#ifdef TOMATO64
#include "api.h"
#include "storage.h"
#ifdef TOMATO64_BE14000
#include "panel.h"
#endif /* TOMATO64_BE14000 */
#ifdef TOMATO64_HAS_MT7996APP
#include "mt7996app.h"
#endif /* TOMATO64_HAS_MT7996APP */
#ifdef TOMATO64_HAS_BONDING
#include "bonding.h"
#endif /* TOMATO64_HAS_BONDING */
#ifdef TCONFIG_DOCKER
#include "docker_api.h"
#endif /* TCONFIG_DOCKER */
#endif /* TOMATO64 */

#include <sys/sysinfo.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <time.h>
#include <ctype.h>
#include <fcntl.h>
#ifdef TCONFIG_DNSCRYPT
 #include <sys/file.h>
#endif

#define	V_NONE			VT_NONE,	{ }, 			{ }
#define V_01			VT_RANGE,	{ .l = 0 },		{ .l = 1 }
#define V_PORT			VT_RANGE,	{ .l = 2 },		{ .l = 65535 }
#define V_ONOFF			VT_LENGTH,	{ .i = 2 },		{ .i = 3 }
#define V_WORD			VT_LENGTH,	{ .i = 1 },		{ .i = 16 }
#define V_LENGTH(min, max)	VT_LENGTH,	{ .i = min },		{ .i = max }
#define V_TEXT(min, max)	VT_TEXT,	{ .i = min },		{ .i = max }
#define V_RANGE(min, max)	VT_RANGE,	{ .l = min },		{ .l = max }
#define V_IP			VT_IP,		{ .i = 1 },		{ }
#define V_IPOPT			VT_IP,		{ .i = 0 },		{ }
#define	V_OCTET			VT_RANGE,	{ .l = 0 },		{ .l = 255 }
#define V_NUM			VT_RANGE,	{ .l = 0 },		{ .l = 0x7FFFFFFF }
#define	V_TEMP			VT_TEMP,	{ }, 			{ }
#ifdef TCONFIG_IPV6
#define V_IPV6(required)	VT_IPV6,	{ .i = required },	{ }
#endif
#if MWAN_MAX < 1 || MWAN_MAX > 8
 #error "Unsupported MWAN_MAX range"
#endif
#if BRIDGE_COUNT < 1 || BRIDGE_COUNT > 16
 #error "Unsupported BRIDGE_COUNT range"
#endif
#ifdef TOMATO64
 #if WIFI_PHY_COUNT < 1 || WIFI_PHY_COUNT > 10
  #error "Unsupported WIFI_PHY_COUNT range"
 #endif
 #if WIFI_IFACE_COUNT < 1 || WIFI_IFACE_COUNT > 16
  #error "Unsupported WIFI_IFACE_COUNT range"
 #endif
#endif /* TOMATO64 */
#ifdef TCONFIG_OPENVPN
 #if OVPN_CLIENT_COUNT < 1 || OVPN_CLIENT_COUNT > 10
  #error "Unsupported OVPN_CLIENT_COUNT range"
 #endif
 #if OVPN_SERVER_COUNT < 1 || OVPN_SERVER_COUNT > 6
  #error "Unsupported OVPN_SERVER_COUNT range"
 #endif
#endif
#ifdef TCONFIG_WIREGUARD
 #if WG_INTERFACE_COUNT < 1 || WG_INTERFACE_COUNT > 8
  #error "Unsupported WG_INTERFACE_COUNT range"
 #endif
#endif

/* needed by logmsg() */
#define LOGMSG_DISABLE	DISABLE_SYSLOG_OS
#define LOGMSG_NVDEBUG	"tomato_debug"


char *post_buf = NULL;
int rboot = 0;
#ifdef TOMATO64_X86_64
int fastrboot = 0;
#endif /* TOMATO64_X86_64 */
extern int post;

#if defined(TCONFIG_BCMARM) || defined(TCONFIG_MIPSR2)
static void asp_discovery(int argc, char **argv);
#endif
static void asp_css(int argc, char **argv);
#ifdef TOMATO64
static void asp_inline_css(int argc, char **argv);
static void asp_inline_favicon(int argc, char **argv);
static void asp_inline_spinner(int argc, char **argv);
#endif /* TOMATO64 */
static void asp_resmsg(int argc, char **argv);
static void asp_resreset(int argc, char **argv);

typedef union {
	int i;
	long l;
	const char *s;
} nvset_varg_t;

typedef struct {
	const char *name;
	enum {
		VT_NONE,	/* no checking */
		VT_LENGTH,	/* check length of string */
		VT_TEXT,	/* strip \r, check length of string */
		VT_RANGE,	/* expect an integer, check range */
		VT_IP,		/* expect an ip address */
		VT_MAC,		/* expect a mac address */
#ifdef TCONFIG_IPV6
		VT_IPV6,	/* expect an ipv6 address */
#endif
		VT_TEMP		/* no checks, no commit */
	} vtype;
	nvset_varg_t va;
	nvset_varg_t vb;
} nvset_t;

typedef struct {
	const nvset_t *v;
	int write;
	int dirty;
} nv_list_t;

const aspapi_t aspapi[] = {
	{ "activeroutes",		asp_activeroutes		},
	{ "arplist",			asp_arplist			},
	{ "bandwidth",			asp_bandwidth			},
	{ "build_time",			asp_build_time			},
	{ "cgi_get",			asp_cgi_get			},
	{ "compmac",			asp_compmac			},
	{ "ctcount",			asp_ctcount			},
	{ "ctdump",			asp_ctdump			},
	{ "ctrate",			asp_ctrate			},
	{ "ddnsx",			asp_ddnsx			},
	{ "devlist",			asp_devlist			},
	{ "showlog",			asp_showsyslog			},
	{ "webmon",			asp_webmon			},
	{ "dhcpc_time",			asp_dhcpc_time			},
	{ "dns",			asp_dns				},
	{ "ident",			asp_ident			},
	{ "lanip",			asp_lanip			},
#ifndef TOMATO64
#ifdef TCONFIG_L7
	{ "layer7",			asp_layer7			},
#endif
#endif /* TOMATO64 */
	{ "link_uptime",		asp_link_uptime			},
	{ "netdev",			asp_netdev			},

	{ "iptraffic",			asp_iptraffic			},
	{ "iptmon",			asp_iptmon			},

#ifdef TOMATO64
#ifdef TCONFIG_QUOTAS
	{ "quotas",			asp_quotas			},
#endif
#endif /* TOMATO64 */

#ifdef TOMATO64
	{ "ndpi",			asp_ndpi			},
	{ "wireless",			asp_wireless			},
#endif /* TOMATO64 */
	{ "notice",			asp_notice			},
	{ "nv",				asp_nv				},
	{ "nvram",			asp_nvram 			},
	{ "nvramseq",			asp_nvramseq			},
	{ "nvstat",			asp_nvstat			},
	{ "jsdefaults",			asp_jsdefaults			},
	{ "psup",			asp_psup			},
	{ "qrate",			asp_qrate			},
	{ "resmsg",			asp_resmsg			},
	{ "resreset",			asp_resreset			},
	{ "rrule",			asp_rrule			},
	{ "statfs",			asp_statfs			},
	{ "sysinfo",			asp_sysinfo			},
#if 0
	{ "jiffies",			asp_jiffies			},
#endif
	{ "time",			asp_time			},
	{ "ntp",			asp_ntp			},
#ifdef TCONFIG_UPNP
	{ "upnpinfo",			asp_upnpinfo			},
#endif /* TCONFIG_UPNP */
	{ "version",			asp_version			},
	{ "wanstatus",			asp_wanstatus			},
	{ "wanup",			asp_wanup			},
#ifdef TCONFIG_PPTPD
	{ "pptpd_userol",		asp_pptpd_userol		},
#endif
	{ "wlstats",			asp_wlstats			},
	{ "wlclient",			asp_wlclient			},
	{ "wlnoise",			asp_wlnoise			},
	{ "wlscan",			asp_wlscan			},
	{ "wlchannels",			asp_wlchannels			},
	{ "wlcountries",		asp_wlcountries			},
	{ "wlifaces",			asp_wlifaces			},
	{ "wlbands",			asp_wlbands			},
#ifdef TOMATO64
	{ "wlinfo",			asp_wlinfo			},
#endif /* TOMATO64 */
#ifdef TCONFIG_USB
	{ "usbdevices",			asp_usbdevices			},
#endif
#ifdef TCONFIG_SDHC
	{ "mmcid",			asp_mmcid			},	/* MMC Support */
#endif
	{ "etherstates",		asp_etherstates			},	/* Ethernet States */
	{ "anonupdate",			asp_anonupdate			},	/* Tomato update notification system */
#ifdef TCONFIG_IPV6
	{ "calc6rdlocalprefix",		asp_calc6rdlocalprefix		},
#endif
	{ "css",			asp_css				},
#ifdef TOMATO64
	{ "inline_css",			asp_inline_css			},
	{ "inline_favicon",		asp_inline_favicon		},
	{ "inline_spinner",		asp_inline_spinner		},
#endif /* TOMATO64 */
#if defined(TCONFIG_BCMARM) || defined(TCONFIG_MIPSR2)
	{ "discovery",			asp_discovery			},
#endif
#ifdef TCONFIG_STUBBY
	{ "stubby_presets",		asp_stubby_presets		},
#endif
#ifdef TCONFIG_DNSCRYPT
	{ "dnscrypt_presets",		asp_dnscrypt_presets		},
#endif
#ifdef TOMATO64
	{ "cpufreq",			asp_cpufreq			},
	{ "storage",			asp_storage			},
#ifdef TOMATO64_HAS_BONDING
	{ "bondstatus",			asp_bondstatus			},
#endif /* TOMATO64_HAS_BONDING */
#endif
	{ NULL,				NULL				}
};

#define WAN_BLOCK_CORE(i) \
	/* always: */ \
	{ "wan" #i "_proto",		V_LENGTH(1, 16)			}, /* disabled, dhcp, static, pppoe, pptp, l2tp */ \
	{ "wan" #i "_weight",		V_RANGE(0, 256)			}, \
	{ "wan" #i "_ipaddr",		V_IP				}, \
	{ "wan" #i "_netmask",		V_IP				}, \
	{ "wan" #i "_gateway",		V_IP				}, \
	{ "wan" #i "_hwaddr",		V_TEXT(0, 17)			}, /* WAN interface MAC address */ \
	{ "wan" #i "_iface",		V_TEXT(0, 8)			}, \
	{ "wan" #i "_ifname",		V_TEXT(0, 8)			}, \
	{ "wan" #i "_l2tp_server_ip",	V_LENGTH(0, 128)		}, \
	{ "wan" #i "_pptp_server_ip",	V_LENGTH(0, 128)		}, \
	{ "wan" #i "_pptp_dhcp",	V_01				}, \
	{ "wan" #i "_ppp_username",	V_LENGTH(0, 60)			}, \
	{ "wan" #i "_ppp_passwd",	V_LENGTH(0, 60)			}, \
	{ "wan" #i "_ppp_service",	V_LENGTH(0, 50)			}, \
	{ "wan" #i "_ppp_demand",	V_01				}, \
	{ "wan" #i "_ppp_demand_dnsip",	V_IP				}, \
	{ "wan" #i "_ppp_custom",	V_LENGTH(0, 256)		}, \
	{ "wan" #i "_ppp_idletime",	V_RANGE(0, 1440)		}, \
	{ "wan" #i "_ppp_redialperiod",	V_RANGE(1, 86400)		}, \
	{ "wan" #i "_mtu_enable",	V_01				}, \
	{ "wan" #i "_mtu",		V_RANGE(576, 1500)		}, \
	{ "wan" #i "_modem_ipaddr",	V_IP				}, \
	{ "wan" #i "_pppoe_lei",	V_RANGE(1, 60)			}, \
	{ "wan" #i "_pppoe_lef",	V_RANGE(1, 10)			}, \
/* #ifndef TOMATO64 \
	{ "wan" #i "_sta",		V_LENGTH(0, 10)			}, \
   #else */ \
	{ "wan" #i "_sta",		V_LENGTH(0, 15)			}, \
/* #endif TOMATO64 */ \
	{ "wan" #i "_dns",		V_LENGTH(0, 50)			}, /* ip ip ip */ \
	{ "wan" #i "_dns_auto",		V_01				}, \
	{ "wan" #i "_addget",		V_01				}, \
	{ "wan" #i "_ckmtd",		V_LENGTH(1, 2)			}, /* check method: 1 - ping, 2 - traceroute, 3 - curl */ \
	{ "wan" #i "_ck_pause",		V_01				}, /* skip mwwatchdog check for this wan */ \
	{ "wan" #i "_mac",		V_LENGTH(0, 17)			}, \
	{ "wan" #i "_qos_obw",		V_RANGE(10, 99999999)		}, \
	{ "wan" #i "_qos_ibw",		V_RANGE(10, 99999999)		}, \
	{ "wan" #i "_qos_overhead",	V_RANGE(-127, 128)		}, \
/* #ifndef TOMATO64 \
	{ "wan" #i "_ifnameX",		V_TEXT(0, 8)			},
   #else */ \
	{ "wan" #i "_ifnameX",		V_TEXT(0, 100)			}, \
	{ "wan" #i "_ifnameX_vlan",	V_TEXT(0, 8)			},
/* #endif TOMATO64 */ \
#ifdef TCONFIG_BCMARM
 #define WAN_BLOCK_BCMARM(i) \
	{ "wan" #i "_qos_encap",	V_NUM				},
#else
 #define WAN_BLOCK_BCMARM(i)
#endif
#ifdef TCONFIG_USB
 #define WAN_BLOCK_USB(i) \
	{ "wan" #i "_modem_pin",	V_LENGTH(0, 6)			}, \
	{ "wan" #i "_modem_dev",	V_LENGTH(0, 14)			}, /* /dev/ttyUSB0, /dev/cdc-wdm1... */ \
	{ "wan" #i "_modem_init",	V_LENGTH(0, 25)			}, \
	{ "wan" #i "_modem_apn",	V_LENGTH(0, 25)			}, \
	{ "wan" #i "_modem_speed",	V_LENGTH(0, 6)			}, \
	{ "wan" #i "_modem_band",	V_LENGTH(0, 16)			}, /* all - 7FFFFFFFFFFFFFFF, 800MHz - 80000, 1800MHz - 4, 2100MHz - 1, 2600MHz - 40 */ \
	{ "wan" #i "_modem_roam",	V_RANGE(0, 3)			}, /* 0 not supported, 1 supported, 2 no change, 3 roam only */ \
	{ "wan" #i "_modem_if",		V_LENGTH(0, 4)			}, /* eth2, eth1... */ \
	{ "wan" #i "_modem_type",	V_LENGTH(0, 15)			}, /* hilink, non-hilink, hw-ether, qmi_wwan */ \
	{ "wan" #i "_hilink_ip",	V_IP				}, \
	{ "wan" #i "_status_script",	V_01				},
#else
 #define WAN_BLOCK_USB(i)
#endif
#ifdef TCONFIG_ZEBRA
 #define WAN_BLOCK_ZEBRA(i) \
	/* warning! (asp) */ \
	{ "dr_wan" #i "_tx",		V_LENGTH(0, 32)			}, \
	{ "dr_wan" #i "_rx",		V_LENGTH(0, 32)			},
#else
 #define WAN_BLOCK_ZEBRA(i)
#endif
#ifndef TCONFIG_OPTIMIZE_SIZE_MORE
 #define WAN_BLOCK_EXTRA(i) \
	{ "wan" #i "_ppp_mlppp",	V_01				},
#else
 #define WAN_BLOCK_EXTRA(i)
#endif

#define WAN_BLOCK(i) \
	WAN_BLOCK_CORE(i) \
	WAN_BLOCK_BCMARM(i) \
	WAN_BLOCK_USB(i) \
	WAN_BLOCK_ZEBRA(i) \
	WAN_BLOCK_EXTRA(i)

#ifdef TCONFIG_UPNP
 #define UPNP_LAN(i) \
	{ "upnp_lan" #i,		V_01				},
#else
 #define UPNP_LAN(i)
#endif /* TCONFIG_UPNP */

#define BRIDGE_BLOCK_CORE(i) \
	{ "lan" #i "_ifname",		V_LENGTH(0, 5)			}, \
/* #ifndef TOMATO64 \
	{ "lan" #i "_ifnames",		V_TEXT(0, 64)			}, \
   #else */ \
	{ "lan" #i "_ifnames",		V_TEXT(0, 256)			}, \
	{ "lan" #i "_ifnames_vlan",	V_TEXT(0, 8)			}, \
/* #endif TOMATO64 */ \
	{ "lan" #i "_ipaddr",		V_LENGTH(0, 15)			}, \
	{ "lan" #i "_netmask",		V_LENGTH(0, 15)			}, \
	{ "lan" #i "_proto",		V_LENGTH(0, 6)			}, \
	{ "lan" #i "_stp",		V_LENGTH(0, 1)			}, \
	{ "dhcpd" #i "_startip",	V_LENGTH(0, 15) 		}, \
	{ "dhcpd" #i "_endip",		V_LENGTH(0, 15)			}, \
	{ "dhcpd" #i "_ostatic",	V_01				}, /* ignore DHCP requests from unknown devices on LANX */ \
	{ "dhcp" #i "_lease",		V_LENGTH(0, 5)			}, \
	UPNP_LAN(i) \
	{ "bwl_lan" #i "_enable",	V_01				}, \
	{ "bwl_lan" #i "_dlc",		V_RANGE(0, 99999999)		}, \
	{ "bwl_lan" #i "_ulc",		V_RANGE(0, 99999999)		}, \
	{ "bwl_lan" #i "_dlr",		V_RANGE(0, 99999999)		}, \
	{ "bwl_lan" #i "_ulr",		V_RANGE(0, 99999999)		}, \
	{ "bwl_lan" #i "_prio",		V_RANGE(0, 5)			},
#ifdef TCONFIG_PROXY
 #define BRIDGE_BLOCK_PROXY(i) \
	{ "multicast_lan" #i,		V_01				}, /* on LANX (brX) */ \
	{ "udpxy_lan" #i,		V_01				}, /* listen on LANX (brX) */
#else
 #define BRIDGE_BLOCK_PROXY(i)
#endif
#ifdef TCONFIG_ZEBRA
 #define BRIDGE_BLOCK_ZEBRA(i) \
	{ "dr_lan" #i "_tx",		V_LENGTH(0, 32)			}, /* Dynamic-Routing LAN out */ \
	{ "dr_lan" #i "_rx",		V_LENGTH(0, 32)			}, /* Dynamic-Routing LAN in */
#else
 #define BRIDGE_BLOCK_ZEBRA(i)
#endif
#ifdef TCONFIG_USB_EXTRAS
 #define BRIDGE_BLOCK_USB_EXTRAS(i) \
	{ "dnsmasq_pxelan" #i,		V_01				},
#else
 #define BRIDGE_BLOCK_USB_EXTRAS(i)
#endif

#define BRIDGE_BLOCK(i) \
	BRIDGE_BLOCK_CORE(i) \
	BRIDGE_BLOCK_PROXY(i) \
	BRIDGE_BLOCK_ZEBRA(i) \
	BRIDGE_BLOCK_USB_EXTRAS(i)

#ifdef TOMATO64
/* WiFi per-PHY variables */
#define WIFI_PHY_BLOCK(p) \
	{"wifi_phy" #p "_band",		V_TEXT(2, 2)			}, /* 2G, 5G, 6G */ \
	{"wifi_phy" #p "_mode",		V_TEXT(1, 6)			}, /* n, ac, ax, be, legacy */ \
	{"wifi_phy" #p "_channel",	V_TEXT(1, 4)			}, /* 1 - 165+, auto */ \
	{"wifi_phy" #p "_width",	V_TEXT(2, 3)			}, /* 20, 40, 80, 160, 320 */ \
	{"wifi_phy" #p "_brates",	V_NONE				}, /* legacy b rates */ \
	{"wifi_phy" #p "_cell_density",	V_RANGE(0, 3)			}, /* Coverage cell density */ \
	{"wifi_phy" #p "_noscan",	V_NONE				}, /* Force 40MHz mode */ \
	{"wifi_phy" #p "_power",	V_TEXT(0, 2)			}, /* 0 - 30+ */ \
	{"wifi_phy" #p "_country",	V_TEXT(0, 2)			}, /* 2 Digit Country Code */ \
	{"wifi_phy" #p "_ifaces",	V_RANGE(0, 16)			}, \
	{"wifi_phy" #p "_custom",	V_NONE				}, /* Custom hostapd device config */

/* WiFi per-interface variables (phy p, iface i) */
#define WIFI_IFACE_BLOCK(p, i) \
	{"wifi_phy" #p "iface" #i "_enable",		V_RANGE(0, 1)	}, \
	{"wifi_phy" #p "iface" #i "_mode",		V_TEXT(2, 7)	}, /* Access Point, Client, etc */ \
	{"wifi_phy" #p "iface" #i "_essid",		V_TEXT(0, 32)	}, \
	{"wifi_phy" #p "iface" #i "_bssid",		V_TEXT(0, 17)	}, \
	{"wifi_phy" #p "iface" #i "_network",		V_TEXT(0, 3)	}, /* br0 - br7, none "" */ \
	{"wifi_phy" #p "iface" #i "_hidden",		V_NONE		}, /* Hide SSID */ \
	{"wifi_phy" #p "iface" #i "_wmm",		V_RANGE(0, 1)	}, \
	{"wifi_phy" #p "iface" #i "_uapsd",		V_RANGE(0, 1)	}, \
	{"wifi_phy" #p "iface" #i "_encryption",	V_NONE		}, \
	{"wifi_phy" #p "iface" #i "_cipher",		V_NONE		}, \
	{"wifi_phy" #p "iface" #i "_key",		V_LENGTH(8, 64)	}, \
	{"wifi_phy" #p "iface" #i "_isolate",		V_NONE		}, \
	{"wifi_phy" #p "iface" #i "_br_isolate",	V_NONE		}, \
	{"wifi_phy" #p "iface" #i "_ifname",		V_TEXT(0, 15)	}, \
	{"wifi_phy" #p "iface" #i "_macfilter",		V_TEXT(0, 5)	}, \
	{"wifi_phy" #p "iface" #i "_maclist",		V_NONE		}, \
	{"wifi_phy" #p "iface" #i "_custom",		V_NONE		}, /* Custom hostapd interface config */ \
	{"wifi_phy" #p "iface" #i "_mesh_fwding",	V_RANGE(0, 1)	}, /* Forward mesh peer traffic */ \
	{"wifi_phy" #p "iface" #i "_mesh_rssi_threshold", V_RANGE(-255, 1) }, /* RSSI threshold; 0=off, 1=driver default */ \
	{"wifi_phy" #p "iface" #i "_ieee80211r",		V_01			}, /* 802.11r Fast Transition */ \
	{"wifi_phy" #p "iface" #i "_nasid",			V_TEXT(0, 48)		}, /* NAS ID / R0KH-ID */ \
	{"wifi_phy" #p "iface" #i "_mobility_domain",		V_TEXT(0, 4)		}, /* 4-char hex */ \
	{"wifi_phy" #p "iface" #i "_reassociation_deadline",	V_TEXT(0, 5)		}, /* 1000-65535 TUs */ \
	{"wifi_phy" #p "iface" #i "_ft_over_ds",		V_RANGE(0, 1)		}, /* 0=over-air, 1=over-DS */ \
	{"wifi_phy" #p "iface" #i "_ft_psk_generate_local",	V_01			}, \
	{"wifi_phy" #p "iface" #i "_r0_key_lifetime",		V_TEXT(0, 10)		}, /* minutes */ \
	{"wifi_phy" #p "iface" #i "_r1_key_holder",		V_TEXT(0, 12)		}, /* 6-octet hex */ \
	{"wifi_phy" #p "iface" #i "_pmk_r1_push",		V_01			}, \
	{"wifi_phy" #p "iface" #i "_r0kh",			V_NONE			}, /* DynamicList */ \
	{"wifi_phy" #p "iface" #i "_r1kh",			V_NONE			}, /* DynamicList */ \
	{"wifi_phy" #p "iface" #i "_ieee80211k",		V_01			}, /* 802.11k RRM */ \
	{"wifi_phy" #p "iface" #i "_rrm_neighbor_report",	V_01			}, \
	{"wifi_phy" #p "iface" #i "_rrm_beacon_report",		V_01			}, \
	{"wifi_phy" #p "iface" #i "_time_advertisement",	V_RANGE(0, 2)		}, /* 0=off, 2=UTC */ \
	{"wifi_phy" #p "iface" #i "_time_zone",			V_TEXT(0, 64)		}, \
	{"wifi_phy" #p "iface" #i "_wnm_sleep_mode",		V_01			}, /* 802.11v WNM sleep */ \
	{"wifi_phy" #p "iface" #i "_wnm_sleep_mode_no_keys",	V_01			}, \
	{"wifi_phy" #p "iface" #i "_bss_transition",		V_01			}, /* 802.11v BSS transition */ \
	{"wifi_phy" #p "iface" #i "_proxy_arp",			V_01			}, /* 802.11v ProxyARP */ \
	{"wifi_phy" #p "iface" #i "_mlo",			V_01			}, /* Wi-Fi 7 Multi-Link Operation */ \
	{"wifi_phy" #p "iface" #i "_mlo_links",			V_TEXT(0, 16)		}, /* other logical phys this MLD spans */

/* All 16 ifaces for a given phy */
#define WIFI_PHY_IFACES(p) \
	WIFI_IFACE_BLOCK(p, 0) \
	WIFI_IFACE_BLOCK(p, 1) \
	WIFI_IFACE_BLOCK(p, 2) \
	WIFI_IFACE_BLOCK(p, 3) \
	WIFI_IFACE_BLOCK(p, 4) \
	WIFI_IFACE_BLOCK(p, 5) \
	WIFI_IFACE_BLOCK(p, 6) \
	WIFI_IFACE_BLOCK(p, 7) \
	WIFI_IFACE_BLOCK(p, 8) \
	WIFI_IFACE_BLOCK(p, 9) \
	WIFI_IFACE_BLOCK(p, 10) \
	WIFI_IFACE_BLOCK(p, 11) \
	WIFI_IFACE_BLOCK(p, 12) \
	WIFI_IFACE_BLOCK(p, 13) \
	WIFI_IFACE_BLOCK(p, 14) \
	WIFI_IFACE_BLOCK(p, 15)

/* Complete block: PHY config + all ifaces */
#define WIFI_BLOCK(p) \
	WIFI_PHY_BLOCK(p) \
	WIFI_PHY_IFACES(p)
#endif /* TOMATO64 */

#ifdef TCONFIG_OPENVPN
 #define OVPNS_BLOCK(i) \
	{ "vpns" #i "_poll",		V_RANGE(0, 30)			}, \
	{ "vpns" #i "_if",		V_TEXT(3, 3)			},	/* tap, tun */ \
	{ "vpns" #i "_proto",		V_TEXT(3, 11)			},	/* udp, tcp-server, udp4, tcp4-server, udp6, tcp6-server */ \
	{ "vpns" #i "_port",		V_PORT				}, \
	{ "vpns" #i "_firewall",	V_TEXT(0, 8)			},	/* auto, external, custom */ \
	{ "vpns" #i "_crypt",		V_TEXT(0, 6)			},	/* tls, secret, custom */ \
	{ "vpns" #i "_cipher",		V_TEXT(0, 16)			}, \
	{ "vpns" #i "_ncp_ciphers",	V_TEXT(0, 128)			}, \
	{ "vpns" #i "_digest",		V_TEXT(0, 15)			}, \
	{ "vpns" #i "_dhcp",		V_01				}, \
	{ "vpns" #i "_r1",		V_IP				}, \
	{ "vpns" #i "_r2",		V_IP				}, \
	{ "vpns" #i "_sn",		V_IP				}, \
	{ "vpns" #i "_nm",		V_IP				}, \
	{ "vpns" #i "_local",		V_IP				}, \
	{ "vpns" #i "_remote",		V_IP				}, \
	{ "vpns" #i "_reneg",		V_RANGE(-1, 2147483647)		}, \
	{ "vpns" #i "_hmac",		V_RANGE(-1, 4)			}, \
	{ "vpns" #i "_plan",		V_NONE				}, \
	{ "vpns" #i "_pdns",		V_01				}, \
	{ "vpns" #i "_rgw",		V_01				}, \
	{ "vpns" #i "_userpass",	V_01				}, \
	{ "vpns" #i "_nocert",		V_01				}, \
	{ "vpns" #i "_users_val",	V_NONE				}, \
	{ "vpns" #i "_custom",		V_NONE				}, \
	{ "vpns" #i "_ccd",		V_01				}, \
	{ "vpns" #i "_c2c",		V_01				}, \
	{ "vpns" #i "_ccd_excl",	V_01				}, \
	{ "vpns" #i "_ccd_val",		V_NONE				}, \
	{ "vpns" #i "_static",		V_NONE				}, \
	{ "vpns" #i "_ca",		V_NONE				}, \
	{ "vpns" #i "_ca_key",		V_NONE				}, \
	{ "vpns" #i "_crt",		V_NONE				}, \
	{ "vpns" #i "_crl",		V_NONE				},	/* certificate revocation list */ \
	{ "vpns" #i "_key",		V_NONE				}, \
	{ "vpns" #i "_dh",		V_NONE				}, \
	{ "vpns" #i "_br",		V_LENGTH(0, 50)			}, \
/* #ifdef TOMATO64 */ \
	{ "vpns" #i "_dco",		V_01				}, \
/* #endif TOMATO64 */ \
	{ "vpns" #i "_ecdh",		V_01				},	/* when using ECDH */

 #define OVPNC_BLOCK(i) \
	{ "vpnc" #i "_poll",		V_RANGE(0, 30)			}, \
	{ "vpnc" #i "_tchk",		V_01				},	/* check if tunnel is up */ \
	{ "vpnc" #i "_tunchk",		V_IPOPT				},	/* IP to check the tunnel */ \
	{ "vpnc" #i "_if",		V_TEXT(3, 3)			},	/* tap, tun */ \
	{ "vpnc" #i "_bridge",		V_01				}, \
	{ "vpnc" #i "_nat",		V_01				}, \
	{ "vpnc" #i "_proto",		V_TEXT(3, 11)			},	/* udp, tcp-client, udp4, tcp4-client, udp6, tcp6-client */ \
	{ "vpnc" #i "_addr",		V_NONE				}, \
	{ "vpnc" #i "_port",		V_PORT				}, \
	{ "vpnc" #i "_retry",		V_RANGE(-1, 32767)		},	/* -1 infinite, 0 disabled, >= 1 custom */ \
	{ "vpnc" #i "_firewall",	V_TEXT(0, 6)			},	/* auto, custom */ \
	{ "vpnc" #i "_crypt",		V_TEXT(0, 6)			},	/* tls, secret, custom */ \
	{ "vpnc" #i "_cipher",		V_TEXT(0, 16)			}, \
	{ "vpnc" #i "_ncp_ciphers",	V_TEXT(0, 128)			}, \
	{ "vpnc" #i "_digest",		V_TEXT(0, 15)			}, \
	{ "vpnc" #i "_local",		V_IP				}, \
	{ "vpnc" #i "_remote",		V_IP				}, \
	{ "vpnc" #i "_nm",		V_IP				}, \
	{ "vpnc" #i "_reneg",		V_RANGE(-1, 2147483647)		}, \
	{ "vpnc" #i "_hmac",		V_RANGE(-1, 4)			}, \
	{ "vpnc" #i "_adns",		V_RANGE(0, 3)			}, \
	{ "vpnc" #i "_rgw",		V_RANGE(0, 3)			}, \
	{ "vpnc" #i "_gw",		V_TEXT(0, 15)			}, \
	{ "vpnc" #i "_custom",		V_NONE				}, \
	{ "vpnc" #i "_static",		V_NONE				}, \
	{ "vpnc" #i "_ca",		V_NONE				}, \
	{ "vpnc" #i "_crt",		V_NONE				}, \
	{ "vpnc" #i "_key",		V_NONE				}, \
	{ "vpnc" #i "_userauth",	V_01				}, \
	{ "vpnc" #i "_username",	V_TEXT(0, 50)			}, \
	{ "vpnc" #i "_password",	V_TEXT(0, 70)			}, \
	{ "vpnc" #i "_useronly",	V_01				}, \
	{ "vpnc" #i "_tlsremote",	V_01				},	/* remote-cert-tls server */ \
	{ "vpnc" #i "_tlsvername",	V_RANGE(0, 3)			},	/* verify-x509-name: 0 - disabled, 1 - Common Name, 2 - Common Name Prefix, 3 - Subject */ \
	{ "vpnc" #i "_cn",		V_NONE				}, \
	{ "vpnc" #i "_br",		V_LENGTH(0, 50)			}, \
	{ "vpnc" #i "_routing_val",	V_NONE				}, \
	{ "vpnc" #i "_fw",		V_01				}, \
/* #ifdef TOMATO64 */ \
	{ "vpnc" #i "_dco",		V_01				}, \
/* #endif TOMATO64 */ \
	{ "vpnc" #i "_prio",		V_NONE				},
#endif /* TCONFIG_OPENVPN */
#ifdef TCONFIG_WIREGUARD
#define WG_BLOCK(i) \
	{ "wg" #i "_enable",		V_01				}, \
	{ "wg" #i "_poll",		V_RANGE(0, 30)			}, \
	{ "wg" #i "_tchk",		V_01				},	/* check if tunnel is up */ \
	{ "wg" #i "_tunchk",		V_IPOPT				},	/* IP to check the tunnel */ \
	{ "wg" #i "_sleep",		V_RANGE(1, 99)			},	/* delay at startup */ \
	{ "wg" #i "_file",		V_TEXT(0, 64)			}, \
	{ "wg" #i "_key",		V_TEXT(0, 44)			}, \
	{ "wg" #i "_endpoint",		V_NONE				}, \
	{ "wg" #i "_port",		V_NONE				}, \
	{ "wg" #i "_ip",		V_TEXT(0, 32)			}, \
	{ "wg" #i "_fwmark",		V_TEXT(0, 8)			}, \
	{ "wg" #i "_mtu",		V_RANGE(0, 1500)		}, \
	{ "wg" #i "_preup",		V_NONE				}, \
	{ "wg" #i "_postup",		V_NONE				}, \
	{ "wg" #i "_predown",		V_NONE				}, \
	{ "wg" #i "_postdown",		V_NONE				}, \
	{ "wg" #i "_aip",		V_TEXT(0, 128)			}, \
	{ "wg" #i "_dns",		V_NONE				}, \
	{ "wg" #i "_ka",		V_RANGE(0, 99)			}, \
	{ "wg" #i "_com",		V_RANGE(0, 3)			}, \
/* #ifndef TOMATO64 \
	{ "wg" #i "_lan",		V_RANGE(0, 15)			},	/ * push LANX for wg0 to peers: bit 0 = LAN0, bit 1 = LAN1, bit 2 = LAN2, bit 3 = WAN3 * / \
   #else */ \
	{ "wg" #i "_lan",		V_RANGE(0, 255)			},	/* push LANX for wg0 to peers: bit 0 = LAN0, bit 1 = LAN1, bit 2 = LAN2, bit 3 = WAN3 */ \
/* #endif TOMATO64 */ \
	{ "wg" #i "_rgw",		V_01				}, \
	{ "wg" #i "_route",		V_NONE				}, \
	{ "wg" #i "_peer_dns",		V_TEXT(0, 128)			}, \
	{ "wg" #i "_peers",		V_NONE				}, \
	{ "wg" #i "_firewall",		V_TEXT(0, 6)			},	/* auto, custom */ \
	{ "wg" #i "_nat",		V_01				}, \
	{ "wg" #i "_fw",		V_01				}, \
	{ "wg" #i "_rgwr",		V_RANGE(1, 3)			}, \
	{ "wg" #i "_routing_val",	V_NONE				}, \
	{ "wg" #i "_prio",		V_NONE				},
#endif /* TCONFIG_WIREGUARD */

static const nvset_t nvset_list[] = {
/* basic-ident */
	{ "router_name",		V_LENGTH(0, 32)			},
	{ "wan_hostname",		V_LENGTH(0, 32)			},
	{ "wan_domain",			V_LENGTH(0, 32)			},

/* basic-time */
	{ "tm_tz",			V_LENGTH(1, 64)			},	/* PST8PDT */
	{ "tm_sel",			V_LENGTH(1, 64)			},	/* PST8PDT */
	{ "tm_dst",			V_01				},
	{ "ntp_updates",		V_RANGE(-1, 24)			},
	{ "ntp_server",			V_LENGTH(1, 150)		},	/* x y z */
	{ "ntpd_ready",			V_01				},	/* is ntp synced? */
	{ "ntpd_enable",		V_RANGE(0, 2)			},	/* ntpd server */
	{ "ntpd_server_redir",		V_01				},	/* intercept ntp requests */

/* basic-static */
	{ "dhcpd_static",		V_LENGTH(0, 108*251)		},	/* 108 (max chars per entry) x 250 entries */

/* basic-ddns */
	{ "ddnsx0",			V_LENGTH(0, 2048)		},
	{ "ddnsx1",			V_LENGTH(0, 2048)		},
#if DDNS_MAX > 2
	{ "ddnsx2",			V_LENGTH(0, 2048)		},
	{ "ddnsx3",			V_LENGTH(0, 2048)		},
#endif
	{ "ddnsx0_cache",		V_LENGTH(0, 1)			},	/* only to clear */
	{ "ddnsx1_cache",		V_LENGTH(0, 1)			},
#if DDNS_MAX > 2
	{ "ddnsx2_cache",		V_LENGTH(0, 1)			},	/* only to clear */
	{ "ddnsx3_cache",		V_LENGTH(0, 1)			},
#endif
	{ "ddnsx0_ip",			V_LENGTH(0, 32)			},
	{ "ddnsx1_ip",			V_LENGTH(0, 32)			},
#if DDNS_MAX > 2
	{ "ddnsx2_ip",			V_LENGTH(0, 32)			},
	{ "ddnsx3_ip",			V_LENGTH(0, 32)			},
#endif
	{ "ddnsx0_save",		V_01				},
	{ "ddnsx1_save",		V_01				},
#if DDNS_MAX > 2
	{ "ddnsx2_save",		V_01				},
	{ "ddnsx3_save",		V_01				},
#endif
	{ "ddnsx0_refresh",		V_RANGE(0, 365)			},
	{ "ddnsx1_refresh",		V_RANGE(0, 365)			},
#if DDNS_MAX > 2
	{ "ddnsx2_refresh",		V_RANGE(0, 365)			},
	{ "ddnsx3_refresh",		V_RANGE(0, 365)			},
#endif
	{ "ddnsx0_cktime",		V_RANGE(5, 99999)		},
	{ "ddnsx1_cktime",		V_RANGE(5, 99999)		},
#if DDNS_MAX > 2
	{ "ddnsx2_cktime",		V_RANGE(5, 99999)		},
	{ "ddnsx3_cktime",		V_RANGE(5, 99999)		},
#endif
	{ "ddnsx0_opendns",		V_RANGE(0, 15)			},	/* enable opendns as DNS for Dynamic DNS Client 1: bit 0 = WAN0, bit 1 = WAN1, bit 2 = WAN2, bit 3 = WAN3 */
	{ "ddnsx1_opendns",		V_RANGE(0, 15)			},	/* enable opendns as DNS for Dynamic DNS Client 2: bit 0 = WAN0, bit 1 = WAN1, bit 2 = WAN2, bit 3 = WAN3 */
#if DDNS_MAX > 2
	{ "ddnsx2_opendns",		V_RANGE(0, 15)			},	/* enable opendns as DNS for Dynamic DNS Client 3: bit 0 = WAN0, bit 1 = WAN1, bit 2 = WAN2, bit 3 = WAN3 */
	{ "ddnsx3_opendns",		V_RANGE(0, 15)			},	/* enable opendns as DNS for Dynamic DNS Client 4: bit 0 = WAN0, bit 1 = WAN1, bit 2 = WAN2, bit 3 = WAN3 */
#endif
	{ "ddnsx_custom_if",		V_LENGTH(0, 6)			},

/* basic-network */
	/* WAN */
	{ "mwan_num",			V_RANGE(1, MWAN_MAX)		},
	{ "mwan_init",			V_01				},
	{ "mwan_cktime",		V_RANGE(0, 3600)		},
	{ "mwan_ckdst",			V_LENGTH(0, 64)			},
	{ "mwan_tune_gc",		V_01				},
	{ "mwan_state_init",		V_01				},
	{ "pbr_rules",			V_LENGTH(0, 2048)		},

	{ "wan_proto",			V_LENGTH(1, 16)			},	/* disabled, dhcp, static, pppoe, pptp, l2tp */
	{ "wan_weight",			V_RANGE(0, 256)			},
	{ "wan_ipaddr",			V_IP				},
	{ "wan_netmask",		V_IP				},
	{ "wan_gateway",		V_IP				},
	{ "wan_hwaddr",			V_TEXT(0, 17)			},	/* WAN interface MAC address */
	{ "wan_iface",			V_TEXT(0, 8)			},
	{ "wan_ifname",			V_TEXT(0, 8)			},
	{ "hb_server_ip",		V_LENGTH(0, 32)			},
	{ "wan_l2tp_server_ip",		V_LENGTH(0, 128)		},
	{ "wan_pptp_server_ip",		V_LENGTH(0, 128)		},
	{ "wan_pptp_dhcp",		V_01				},
	{ "wan_ppp_username",		V_LENGTH(0, 60)			},
	{ "wan_ppp_passwd",		V_LENGTH(0, 60)			},
	{ "wan_ppp_service",		V_LENGTH(0, 50)			},
	{ "wan_ppp_demand",		V_01				},
	{ "wan_ppp_demand_dnsip",	V_IP				},
	{ "wan_ppp_custom",		V_LENGTH(0, 256)		},
	{ "wan_ppp_idletime",		V_RANGE(0, 1440)		},
	{ "wan_ppp_redialperiod",	V_RANGE(1, 86400)		},
#ifndef TCONFIG_OPTIMIZE_SIZE_MORE
	{ "wan_ppp_mlppp",		V_01				},
#endif
	{ "wan_mtu_enable",		V_01				},
	{ "wan_mtu",			V_RANGE(576, 1500)		},
	{ "wan_modem_ipaddr",		V_IP				},
	{ "wan_pppoe_lei",		V_RANGE(1, 60)			},
	{ "wan_pppoe_lef",		V_RANGE(1, 10)			},
#ifndef TOMATO64
	{ "wan_sta",			V_LENGTH(0, 10)			},
#else
	{ "wan_sta",			V_LENGTH(0, 15)			},
#endif /* TOMATO64 */
	{ "wan_dns",			V_LENGTH(0, 50)			},	/* ip ip ip */
	{ "wan_dns_auto",		V_01				},
	{ "wan_addget",			V_01				},
#ifdef TCONFIG_USB
	{ "wan_hilink_ip",		V_IP				},
	{ "wan_status_script",		V_01				},
#endif
	{ "wan_ckmtd",			V_LENGTH(1, 2)			},	/* check method: 1 - ping, 2 - traceroute, 3 - curl */
	{ "wan_ck_pause",		V_01				},	/* skip mwwatchdog check for this wan */
#ifdef TCONFIG_DNSCRYPT
	{ "dnscrypt_proxy",		V_01				},
	{ "dnscrypt_priority",		V_RANGE(0, 2)			},	/* 0=none, 1=preferred, 2=exclusive */
	{ "dnscrypt_port",		V_PORT				},
	{ "dnscrypt_resolver",		V_LENGTH(0, 40)			},
	{ "dnscrypt_log",		V_RANGE(0, 99)			},
	{ "dnscrypt_manual",		V_01				},
	{ "dnscrypt_update",		V_01				},
	{ "dnscrypt_provider_name",	V_LENGTH(0, 60)			},
	{ "dnscrypt_provider_key",	V_LENGTH(0, 80)			},
	{ "dnscrypt_resolver_address",	V_LENGTH(0, 50)			},
	{ "dnscrypt_ephemeral_keys",	V_01				},
#endif
#ifdef TCONFIG_STUBBY
	{ "stubby_proxy",		V_01				},
	{ "stubby_priority",		V_RANGE(0, 2)			},	/* 0=none, 1=strict-order, 2=no-resolv */
	{ "stubby_port",		V_PORT				},
	{ "stubby_resolvers",		V_LENGTH(0, 1024)		},
	{ "stubby_force_tls13",		V_01				},	/* 0=TLS1.2, 1=TLS1.3 */
	{ "stubby_log",			V_RANGE(0, 7)			},
	{ "stubby_custom",		V_TEXT(0, 4096)			},
#endif
#ifdef TCONFIG_CTRLD
	{ "ctrld_proxy",		V_01				},
	{ "ctrld_priority",		V_RANGE(0, 2)			},
	{ "ctrld_port",			V_PORT				},
	{ "ctrld_protocol",		V_LENGTH(3, 4)			},	/* doh, dot, doh3, doq */
	{ "ctrld_endpoint",		V_LENGTH(1, 255)		},
	{ "ctrld_bootstrap_ip",		V_LENGTH(0, 45)			},
	{ "ctrld_ip_stack",		V_LENGTH(2, 5)			},	/* v4, v6, both, split */
	{ "ctrld_log",			V_LENGTH(4, 5)			},	/* debug, info, warn, error */
	{ "ctrld_filelog",		V_01				},
#endif

	/* LAN */
	{ "lan_ipaddr",			V_IP				},
	{ "lan_netmask",		V_IP				},
	{ "lan_gateway",		V_IP				},
	{ "lan_dns",			V_LENGTH(0, 50)			},	/* ip ip ip */

#if defined(TCONFIG_DNSSEC) || defined(TCONFIG_STUBBY)
	{ "dnssec_enable",		V_01				},
	{ "dnssec_method",		V_RANGE(0, 2)			},	/* 0=dnsmasq, 1=stubby, 2=server only */
#endif

	{ "lan_state",			V_01				},
	{ "lan_desc",			V_01				},
#ifndef TOMATO64
	{ "eth_desc",			V_LENGTH(0, 120)		},
#endif /* TOMATO64 */
	{ "lan_invert",			V_01				},
	{ "lan_dhcp",			V_01				},	/* DHCP client [0|1] - obtain a LAN (br0) IP via DHCP */
	{ "lan_proto",			V_WORD				},	/* static, dhcp */
	{ "dhcpd_startip",		V_LENGTH(0, 15)			},
	{ "dhcpd_endip",		V_LENGTH(0, 15)			},
	{ "dhcpd_ostatic",		V_01				},	/* ignore DHCP requests from unknown devices on LAN0 */
	{ "dhcp_lease",			V_LENGTH(0, 5)			},
	{ "dhcp_moveip",		V_RANGE(0, 2)			},	/* GUI helper for automatic IP change */
	{ "wan_wins",			V_IP				},

#ifdef TCONFIG_USB
	/* 3G/4G MODEM */
	{ "wan_modem_pin",		V_LENGTH(0, 6)			},
	{ "wan_modem_dev",		V_LENGTH(0, 14)			},	/* /dev/ttyUSB0, /dev/cdc-wdm1... */
	{ "wan_modem_init",		V_LENGTH(0, 25)			},
	{ "wan_modem_apn",		V_LENGTH(0, 25)			},
	{ "wan_modem_speed",		V_LENGTH(0, 6)			},
	{ "wan_modem_band",		V_LENGTH(0, 16)			},	/* all - 7FFFFFFFFFFFFFFF, 800MHz - 80000, 1800MHz - 4, 2100MHz - 1, 2600MHz - 40 */
	{ "wan_modem_roam",		V_RANGE(0, 3)			},	/* 0 - not supported, 1 - supported, 2 - no change, 3 - roam only */
	{ "wan_modem_if",		V_LENGTH(0, 4)			},	/* eth2, eth1... */
	{ "wan_modem_type",		V_LENGTH(0, 15)			},	/* hilink, non-hilink, hw-ether, qmi_wwan */
#endif /* TCONFIG_USB */

	/* LAN networks */
	{ "lan_ifname",			V_LENGTH(0, 5)			},

	/* Wireless */
	{ "wl_radio",			V_01				},
#if defined(TCONFIG_BCMARM) || defined(CONFIG_BCMWL6)
	{ "wl_mode",			V_LENGTH(2, 4)			},	/* ap, sta, wet, wds, psta */
#else
	{ "wl_mode",			V_LENGTH(2, 3)			},	/* ap, sta, wet, wds */
#endif
#ifdef CONFIG_BCMWL6
	{ "wl_net_mode",		V_LENGTH(5, 9)			},	/* disabled, mixed, b-only, g-only, bg-mixed, n-only, nac-mixed, ac-only [speedbooster] */
#else
	{ "wl_net_mode",		V_LENGTH(5, 8)			},	/* disabled, mixed, b-only, g-only, bg-mixed, n-only [speedbooster] */
#endif
	{ "wl_ssid",			V_LENGTH(1, 32)			},
	{ "wl_closed",			V_01				},
	{ "wl_channel",			V_RANGE(0, 216)			},

	{ "wl_vifs",			V_LENGTH(0, 64)			},	/* multiple/virtual BSSIDs */

	{ "wl_security_mode",		V_LENGTH(1, 32)			},	/* disabled, radius, wep, wpa_personal, wpa_enterprise, wpa2_personal, wpa2_enterprise */
	{ "wl_radius_ipaddr",		V_IP				},
	{ "wl_radius_port",		V_PORT				},
	{ "wl_radius_key",		V_LENGTH(1, 64)			},
	{ "wl_wep_bit",			V_RANGE(64, 128)		},	/* 64 or 128 */
	{ "wl_passphrase",		V_LENGTH(0, 20)			},
	{ "wl_key",			V_RANGE(1, 4)			},
	{ "wl_key1",			V_LENGTH(0, 26)			},
	{ "wl_key2",			V_LENGTH(0, 26)			},
	{ "wl_key3",			V_LENGTH(0, 26)			},
	{ "wl_key4",			V_LENGTH(0, 26)			},
	{ "wl_crypto",			V_LENGTH(3, 8)			},	/* tkip, aes, tkip+aes */
	{ "wl_wpa_psk",			V_LENGTH(8, 64)			},
#ifdef TCONFIG_RTNPLUS /* RT-N+ */
	{ "wl_wpa_gtk_rekey",		V_RANGE(0, 2592000)		},	/* 0 - disabled; range 1 sec up to 30 days (2592000 sec) */
#else
	{ "wl_wpa_gtk_rekey",		V_RANGE(60, 7200)		},	/* keep good old range for K26 (SDK5.10) */
#endif
	{ "wl_lazywds",			V_01				},
	{ "wl_wds",			V_LENGTH(0, 180)		},	/* mac mac mac (x 10) */

	{ "wl_wds_enable",		V_01				},
	{ "wl_gmode",			V_RANGE(-1, 6)			},
	{ "wl_wep",			V_LENGTH(1, 32)			},	/*  off, on, restricted,tkip,aes,tkip+aes */
	{ "wl_akm",			V_LENGTH(0, 32)			},	/*  wpa, wpa2, psk, psk2, wpa wpa2, psk psk2, "" */
	{ "wl_auth_mode",		V_LENGTH(4, 6)			},	/*  none, radius */
#ifdef TCONFIG_BCMARM
	{ "wl_mfp",			V_RANGE(0, 2)			},	/* Protected Management Frames: 0 - Disable, 1 - Capable, 2 - Required */
#endif
	{ "wl_nmode",			V_NONE				},
	{ "wl_nband",			V_RANGE(0, 2)			},	/* 2 - 2.4GHz, 1 - 5GHz, 0 - Auto */
	{ "wl_nreqd",			V_NONE				},
#if defined(TCONFIG_BCMARM) || defined(CONFIG_BCMWL6)
	{ "wl_nbw_cap",			V_RANGE(0, 3)			},	/* 0 - 20MHz, 1 - 40MHz, 2 - Auto, 3 - 80M */
#else
	{ "wl_nbw_cap",			V_RANGE(0, 2)			},	/* 0 - 20MHz, 1 - 40MHz, 2 - Auto */
#endif
#ifdef CONFIG_BCMWL6
	{ "wl_bss_opmode_cap_reqd",	V_RANGE(0, 3)			},	/* 0 - all possible, 1 - 11g cap., 2 - 11n cap., 3 - 11ac cap. */
#endif
#ifdef TCONFIG_ROAM
	{ "wl_user_rssi",		V_RANGE(-90, 0)			},	/* roaming assistant: disabled by default == 0 , GUI setting range: -90 ~ -45 */
#endif
	{ "wl_nbw",			V_NONE				},
	{ "wl_mimo_preamble",		V_WORD				},	/* 802.11n Preamble: mm/gf/auto/gfbcm */
	{ "wl_nctrlsb",			V_NONE				},	/* none, lower, upper */

/* basic-ipv6 */
#ifdef TCONFIG_IPV6
	{ "ipv6_service",		V_LENGTH(0, 16)			},	/* '', native, native-pd, 6to4, sit, other */
#ifdef TCONFIG_RTNPLUS /* RT-N+ */
	{ "ipv6_debug",			V_01				},	/* enable/show debug infos */
#endif
	{ "ipv6_duid_type",		V_RANGE(1, 4)			},	/* see RFC8415 Section 11; DUID-LLT = 1, DUID-EN = 2, DUID-LL = 3, DUID-UUID = 4 */
	{ "ipv6_ia_na_id",		V_RANGE(0, 255)			},	/* default 0 - Allow to adjust it for some special providers! */
	{ "ipv6_ia_pd_id",		V_RANGE(0, 255)			},	/* default 0 - Allow to adjust it for some special providers! */
	{ "ipv6_prefix",		V_IPV6(0)			},
	{ "ipv6_prefix_length",		V_RANGE(3, 127)			},
	{ "ipv6_rtr_addr",		V_IPV6(0)			},
	{ "ipv6_radvd",			V_01				},
	{ "ipv6_dhcpd",			V_01				},
	{ "ipv6_lease_time",		V_RANGE(1, 720)			},	/* 1 ... up to 720 hours (30 days) IPv6 lease time */
	{ "ipv6_accept_ra",		V_NUM				},
	{ "ipv6_fast_ra",		V_01				},	/* fast RA option --> send frequent RAs */
	{ "ipv6_tun_addr",		V_IPV6(1)			},
	{ "ipv6_tun_addrlen",		V_RANGE(3, 127)			},
	{ "ipv6_ifname",		V_LENGTH(0, 8)			},
	{ "ipv6_tun_v4end",		V_IP				},
	{ "ipv6_relay",			V_RANGE(1, 254)			},
	{ "ipv6_tun_mtu",		V_NUM				},	/* Tunnel MTU */
	{ "ipv6_tun_ttl",		V_NUM				},	/* Tunnel TTL */
	{ "ipv6_dns",			V_LENGTH(0, 40*3)		},	/* ip6 ip6 ip6 */
	{ "ipv6_dns_lan",		V_LENGTH(0, 40*2)		},	/* ip6 ip6 */
	{ "ipv6_6rd_prefix",		V_IPV6(0)			},
	{ "ipv6_6rd_prefix_length",	V_RANGE(3, 127)			},
	{ "ipv6_6rd_borderrelay",	V_IP				},
	{ "ipv6_6rd_ipv4masklen",	V_RANGE(0, 32)			},
	{ "ipv6_vlan",			V_RANGE(0, (1U<<(BRIDGE_COUNT-1))-1)},	/* Enable IPv6: bit 0 = LAN1, bit 1 = LAN2, bit 2 = LAN3 (depending on BRIDGE_COUNT) */
	{ "ipv6_isp_opt",		V_01				},	/* see router/rc/wan.c --> add default route ::/0 */
	{ "ipv6_pdonly",		V_01				},	/* Request DHCPv6 Prefix Delegation Only (send ia-pd and NO send ia-na) */
	{ "ipv6_rapid_commit",		V_01				},	/* DHCP6 client - shorten the address assignment process from a 4-message to a 2-message exchange; default: off --> can cause problems and must be support by the server */	
	{ "ipv6_pd_norelease",		V_01				},	/* DHCP6 client - no prefix/address release on exit */
	{ "ipv6_wan_addr",		V_IPV6(0)			},	/* Static IPv6 Wan Address */
	{ "ipv6_prefix_len_wan",	V_RANGE(3, 64)			},	/* Static IPv6 Wan Prefix Length */
	{ "ipv6_isp_gw",		V_IPV6(0)			},	/* Static IPv6 ISP Router Gateway */
	{ "ipv6_llremote_custom",	V_IPV6(0)			},	/* DHCPv6 PD user defined Gateway - used for default route, usually fe80:: (until provided via IPv6 RAs) */
#endif /* TCONFIG_IPV6 */

/* basic-wfilter */
	{ "wl_macmode",			V_NONE				},	/* allow, deny, disabled */
	{ "wl_maclist",			V_LENGTH(0, 18*201)		},	/* 18 x 200		(11:22:33:44:55:66 ...) */
	{ "macnames",			V_LENGTH(0, 62*201)		},	/* 62 (12+1+48+1) x 50	(112233445566<..>)	todo: re-use */

/* advanced-ctnf */
	{ "ct_max",			V_NUM				},
	{ "ct_tcp_timeout",		V_LENGTH(20, 70)		},
	{ "ct_udp_timeout",		V_LENGTH(5, 15)			},
	{ "ct_timeout",			V_LENGTH(5, 15)			},
	{ "nf_ttl",			V_LENGTH(1, 6)			},
#ifndef TOMATO64
#ifdef TCONFIG_L7
	{ "nf_l7in",			V_01				},
#endif
#else
	{ "nf_ndpi_in",			V_01				},
#endif /* TOMATO64 */
	{ "nf_sip",			V_01				},
	{ "ct_hashsize",		V_NUM				},
	{ "nf_rtsp",			V_01				},
	{ "nf_pptp",			V_01				},
	{ "nf_h323",			V_01				},
	{ "nf_ftp",			V_01				},
	{ "fw_nat_tuning",		V_RANGE(0, 2)			},	/* tcp/udp buffers: 0 - small (default), 1 - medium, 2 - large */

/* advanced-dhcpdns */
	{ "dhcpd_slt",			V_RANGE(-1, 43200)		},	/* -1=infinite, 0=follow normal lease time, >=1 custom */
	{ "dhcpd_dmdns",		V_01				},
	{ "dhcpd_lmax",			V_NUM				},
	{ "dhcpd_gwmode",		V_NUM				},
	{ "dns_intcpt",			V_01				},
	{ "dhcpc_minpkt",		V_01				},
	{ "dhcpc_custom",		V_LENGTH(0, 256)		},
	{ "dns_norebind",		V_01				},
	{ "dns_fwd_local",		V_01				},	/* forward queries for local domain to upstream DNS server */
	{ "dns_priv_override",		V_01				},	/* override DoH */
	{ "dns_block_dotq",		V_01				},	/* block forwarded DoT/DoQ in firewall */
	{ "dnsmasq_debug",		V_01				},
	{ "dnsmasq_custom",		V_TEXT(0, 4096)			},
	{ "dnsmasq_q",			V_RANGE(0, 7)			},	/* bitfield quiet bit0=dhcp, 1=dhcp6, 2=ra */
	{ "dnsmasq_gen_names",		V_01				},	/* generate a name for DHCP clients which do not otherwise have one */
	{ "dnsmasq_edns_size",		V_RANGE(512, 4096)		},	/* dnsmasq EDNS packet size (default 1280) */
	{ "dnsmasq_safe",		V_01				},	/* should dnsmasq starts in safe mode? (without custom config and /etc/dnsmasq.custom file */
	{ "dnsmasq_norestart",		V_01				},	/* to disable periodic checking if dnsmasq is up via check_services() */
#ifdef TCONFIG_TOR
	{ "dnsmasq_onion_support",	V_01				},
#endif
#ifdef TCONFIG_USB_EXTRAS
	{ "dnsmasq_tftp",		V_01				},
	{ "dnsmasq_tftp_path",		V_TEXT(0, 128)			},
	{ "dnsmasq_pxelan",		V_01				},
#endif
#ifdef TCONFIG_MDNS
	{ "mdns_enable",		V_01				},
	{ "mdns_reflector",		V_01				},
	{ "mdns_debug",			V_01				},
#endif

/* advanced-firewall */
	{ "block_wan",			V_01				},
	{ "block_wan_limit",		V_01				},
	{ "block_wan_limit_icmp",	V_RANGE(1, 300)			},
#ifdef TCONFIG_PROXY
	{ "multicast_pass",		V_01				},
	{ "multicast_lan",		V_01				},
	{ "multicast_quickleave",	V_01				},
	{ "multicast_custom",		V_TEXT(0, 2048)			},
	{ "udpxy_enable",		V_01				},
	{ "udpxy_lan",			V_01				},
	{ "udpxy_stats",		V_01				},
	{ "udpxy_clients",		V_RANGE(1, 5000)		},
	{ "udpxy_port",			V_RANGE(0, 65535)		},
	{ "udpxy_wanface",		V_TEXT(0, 8)			},	/* alternative wanface */
#endif /* TCONFIG_PROXY */
	{ "block_loopback",		V_01				},
	{ "nf_loopback",		V_NUM				},
	{ "fw_strict_input",		V_01				},
	{ "ne_syncookies",		V_01				},
	{ "DSCP_fix_enable",		V_01				},
#if defined(TOMATO64) && defined(TCONFIG_FULLCONENAT)
	{ "ne_snat",			V_RANGE(0, 2)			},	/* 0=MASQUERADE, 1=SNAT, 2=FULLCONENAT */
#else
	{ "ne_snat",			V_01				},
#endif /* TOMATO64 && TCONFIG_FULLCONENAT */
	{ "wan_dhcp_pass",		V_01				},
	{ "ipsec_pass",			V_RANGE(0, 3)			},	/* Enable IPSec Passthrough */
	{ "fw_blackhole",		V_01				},	/* MTU black hole detection */
	{ "tcp_clamp_disable",		V_01				},	/* Adjust TCP MSS for forwarded traffic on WAN and VPN interfaces to avoid MTU-related connection issues. */
#ifdef TCONFIG_EMF
	{ "emf_entry",			V_NONE				},
	{ "emf_uffp_entry",		V_NONE				},
	{ "emf_rtport_entry",		V_NONE				},
	{ "emf_enable",			V_01				},
#endif

/* advanced-adblock */
#ifdef TCONFIG_ADBLOCK
	{ "adblock_enable",		V_01				},
	{ "adblock_blacklist",		V_LENGTH(0, 4096)		},
	{ "adblock_blacklist_custom",	V_LENGTH(0, 4096)		},
	{ "adblock_whitelist",		V_LENGTH(0, 4096)		},
	{ "adblock_logs",		V_RANGE(0, 7)			},
	{ "adblock_limit",		V_LENGTH(0, 32)			},
	{ "adblock_path",		V_LENGTH(0, 64)			},
#endif /* TCONFIG_ADBLOCK */

/* advanced-misc */
#ifdef TCONFIG_BCMARM
	{ "wait_time",			V_RANGE(0, 30)			},
#else
	{ "wait_time",			V_RANGE(3, 20)			},
#endif
	{ "wan_speed",			V_RANGE(0, 4)			},
	{ "jumbo_frame_enable",		V_01				},	/* Jumbo Frames support (for RT-N16/WNR3500L) */
	{ "jumbo_frame_size",		V_RANGE(1, 9720)		},
#ifdef CONFIG_BCMWL5
	{ "ctf_disable",		V_01				},
#endif
#ifdef TCONFIG_BCMFA
	{ "ctf_fa_mode",		V_01				},
#endif
#ifdef TCONFIG_BCMNAT
	{ "bcmnat_disable",		V_01				},
#endif
#ifdef TCONFIG_BCMARM
	{ "porthealth_cfg",		V_LENGTH(0, 128)		},
#endif
#ifdef TOMATO64
	{ "zram_enable",		V_01				},
	{ "zram_size",			V_RANGE(0, 32768)		},	/* 0 = auto, max 32GB */
	{ "zram_priority",		V_RANGE(-1, 32767)		},	/* swap priority */
	{ "zram_comp_algo",		V_LENGTH(1, 16)			},	/* compression algorithm name */
	{ "cpu_governor",		V_LENGTH(0, 16)			},	/* CPU frequency governor */
#endif

/* advanced-vlan */
#ifndef TOMATO64
	{ "vlan0ports",			V_TEXT(0, 17)			},
	{ "vlan1ports",			V_TEXT(0, 17)			},
	{ "vlan2ports",			V_TEXT(0, 17)			},
	{ "vlan3ports",			V_TEXT(0, 17)			},
	{ "vlan4ports",			V_TEXT(0, 17)			},
	{ "vlan5ports",			V_TEXT(0, 17)			},
	{ "vlan6ports",			V_TEXT(0, 17)			},
	{ "vlan7ports",			V_TEXT(0, 17)			},
	{ "vlan8ports",			V_TEXT(0, 17)			},
	{ "vlan9ports",			V_TEXT(0, 17)			},
	{ "vlan10ports",		V_TEXT(0, 17)			},
	{ "vlan11ports",		V_TEXT(0, 17)			},
	{ "vlan12ports",		V_TEXT(0, 17)			},
	{ "vlan13ports",		V_TEXT(0, 17)			},
	{ "vlan14ports",		V_TEXT(0, 17)			},
	{ "vlan15ports",		V_TEXT(0, 17)			},
	{ "vlan0hwname",		V_TEXT(0, 8)			},
	{ "vlan1hwname",		V_TEXT(0, 8)			},
	{ "vlan2hwname",		V_TEXT(0, 8)			},
	{ "vlan3hwname",		V_TEXT(0, 8)			},
	{ "vlan4hwname",		V_TEXT(0, 8)			},
	{ "vlan5hwname",		V_TEXT(0, 8)			},
	{ "vlan6hwname",		V_TEXT(0, 8)			},
	{ "vlan7hwname",		V_TEXT(0, 8)			},
	{ "vlan8hwname",		V_TEXT(0, 8)			},
	{ "vlan9hwname",		V_TEXT(0, 8)			},
	{ "vlan10hwname",		V_TEXT(0, 8)			},
	{ "vlan11hwname",		V_TEXT(0, 8)			},
	{ "vlan12hwname",		V_TEXT(0, 8)			},
	{ "vlan13hwname",		V_TEXT(0, 8)			},
	{ "vlan14hwname",		V_TEXT(0, 8)			},
	{ "vlan15hwname",		V_TEXT(0, 8)			},
	{ "wan_ifnameX",		V_TEXT(0, 8)			},
	{ "lan_ifnames",		V_TEXT(0, 64)			},
#else
	{ "vlan0ports",			V_TEXT(0, 40)			},
	{ "vlan1ports",			V_TEXT(0, 40)			},
	{ "vlan2ports",			V_TEXT(0, 40)			},
	{ "vlan3ports",			V_TEXT(0, 40)			},
	{ "vlan4ports",			V_TEXT(0, 40)			},
	{ "vlan5ports",			V_TEXT(0, 40)			},
	{ "vlan6ports",			V_TEXT(0, 40)			},
	{ "vlan7ports",			V_TEXT(0, 40)			},
	{ "vlan8ports",			V_TEXT(0, 40)			},
	{ "vlan9ports",			V_TEXT(0, 40)			},
	{ "vlan10ports",		V_TEXT(0, 40)			},
	{ "vlan11ports",		V_TEXT(0, 40)			},
	{ "vlan12ports",		V_TEXT(0, 40)			},
	{ "vlan13ports",		V_TEXT(0, 40)			},
	{ "vlan14ports",		V_TEXT(0, 40)			},
	{ "vlan15ports",		V_TEXT(0, 40)			},
	{ "vlan0hwname",		V_TEXT(0, 100)			},
	{ "vlan1hwname",		V_TEXT(0, 100)			},
	{ "vlan2hwname",		V_TEXT(0, 100)			},
	{ "vlan3hwname",		V_TEXT(0, 100)			},
	{ "vlan4hwname",		V_TEXT(0, 100)			},
	{ "vlan5hwname",		V_TEXT(0, 100)			},
	{ "vlan6hwname",		V_TEXT(0, 100)			},
	{ "vlan7hwname",		V_TEXT(0, 100)			},
	{ "vlan8hwname",		V_TEXT(0, 100)			},
	{ "vlan9hwname",		V_TEXT(0, 100)			},
	{ "vlan10hwname",		V_TEXT(0, 100)			},
	{ "vlan11hwname",		V_TEXT(0, 100)			},
	{ "vlan12hwname",		V_TEXT(0, 100)			},
	{ "vlan13hwname",		V_TEXT(0, 100)			},
	{ "vlan14hwname",		V_TEXT(0, 100)			},
	{ "vlan15hwname",		V_TEXT(0, 100)			},
	{ "wan_ifnameX_vlan",		V_TEXT(0, 8)			},
	{ "wan_ifnameX",		V_TEXT(0, 100)			},	/* every port of the WAN */
	{ "lan_ifnames",		V_TEXT(0, 256)			},
	{ "lan_ifnames_vlan",		V_TEXT(0, 8)			},
#endif /* TOMATO64 */
	{ "manual_boot_nv",		V_01				},
#ifndef TCONFIG_BCMARM
	{ "trunk_vlan_so",		V_01				},
#endif
#if !defined(CONFIG_BCMWL6) && !defined(TCONFIG_BLINK) /* only mips RT branch */
	{ "vlan0tag",			V_TEXT(0, 5)			},
#endif
	{ "vlan0vid",			V_TEXT(0, 5)			},
	{ "vlan1vid",			V_TEXT(0, 5)			},
	{ "vlan2vid",			V_TEXT(0, 5)			},
	{ "vlan3vid",			V_TEXT(0, 5)			},
	{ "vlan4vid",			V_TEXT(0, 5)			},
	{ "vlan5vid",			V_TEXT(0, 5)			},
	{ "vlan6vid",			V_TEXT(0, 5)			},
	{ "vlan7vid",			V_TEXT(0, 5)			},
	{ "vlan8vid",			V_TEXT(0, 5)			},
	{ "vlan9vid",			V_TEXT(0, 5)			},
	{ "vlan10vid",			V_TEXT(0, 5)			},
	{ "vlan11vid",			V_TEXT(0, 5)			},
	{ "vlan12vid",			V_TEXT(0, 5)			},
	{ "vlan13vid",			V_TEXT(0, 5)			},
	{ "vlan14vid",			V_TEXT(0, 5)			},
	{ "vlan15vid",			V_TEXT(0, 5)			},

/* advanced-mac */
	{ "wan_mac",			V_LENGTH(0, 17)			},
	{ "wl_macaddr",			V_LENGTH(0, 17)			},
	{ "wl_hwaddr",			V_LENGTH(0, 17)			},
#ifdef TCONFIG_RTNPLUS /* RT-N+ */
	{ "wl_clap_hwaddr",		V_LENGTH(0, 17)			},	/* ap mac addr for the FT client (sta/psta/wet) to connect to (default "empty" / not needed) */
#endif

/* advanced-routing */
	{ "routes_static",		V_LENGTH(0, 2048)		},
	{ "dhcpc_33",			V_01				},	/* DHCP Static Route (option 33) */
	{ "dhcpc_121",			V_01				},	/* DHCP Classless Static Route (option 121) */
	{ "force_igmpv2",		V_01				},
	{ "lan_stp",			V_RANGE(0, 1)			},
#ifdef TCONFIG_ZEBRA
	{ "dr_setting",			V_RANGE(0, 3)			},
	{ "dr_lan_tx",			V_LENGTH(0, 32)			},
	{ "dr_lan_rx",			V_LENGTH(0, 32)			},
	{ "dr_wan_tx",			V_LENGTH(0, 32)			},
	{ "dr_wan_rx",			V_LENGTH(0, 32)			},
#endif /* TCONFIG_ZEBRA */

/* advanced-access */
#ifndef TOMATO64
	{ "lan_access",			V_LENGTH(0, 4096)		},
#else
	{ "lan_access",			V_LENGTH(0, 16384)		},
#endif /* TOMATO64 */

/* advanced-wireless */
	{ "wl_country_code",		V_LENGTH(0, 4)			},	/* Country code */
#if defined(TCONFIG_BCMARM) || defined(CONFIG_BCMWL6) || defined(TCONFIG_BLINK)
	{ "wl_country_rev",		V_RANGE(0, 999)			},	/* Country rev */
	{ "0:ccode",			V_LENGTH(0, 2)			},	/* Country code (short version) */
	{ "1:ccode",			V_LENGTH(0, 2)			},	/* Country code (short version) */
	{ "pci/1/1/ccode",		V_LENGTH(0, 2)			},	/* Country code (long version) */
	{ "pci/2/1/ccode",		V_LENGTH(0, 2)			},	/* Country code (long version) */
	{ "0:regrev",			V_RANGE(0, 999)			},	/* regrev (short version) */
	{ "1:regrev",			V_RANGE(0, 999)			},	/* regrev (short version) */
	{ "pci/1/1/regrev",		V_RANGE(0, 999)			},	/* regrev (long version) */
	{ "pci/2/1/regrev",		V_RANGE(0, 999)			},	/* regrev (long version) */
#ifdef TCONFIG_BLINK
	{ "sb/1/ccode",			V_LENGTH(0, 2)			},	/* Country code (SB) */	
	{ "sb/1/regrev",		V_RANGE(0, 999)			},	/* regrev (SB) */
#endif
#ifdef TCONFIG_AC3200
	{ "2:ccode",			V_LENGTH(0, 2)			},	/* Country code (short version) */
	{ "2:regrev",			V_RANGE(0, 999)			},	/* regrev (short version) */
	{ "pci/3/1/ccode",		V_LENGTH(0, 2)			},	/* Country code (long version) */
	{ "pci/3/1/regrev",		V_RANGE(0, 999)			},	/* regrev (long version) */
#endif
#endif /* TCONFIG_BCMARM || CONFIG_BCMWL6 || TCONFIG_BLINK */
	{ "wl_btc_mode",		V_RANGE(0, 2)			},	/* BT Coexistence Mode: 0 (disable), 1 (enable), 2 (preemption) */
#if !defined(CONFIG_BCMWL6) /* only mips RT AND RT-N */
	{ "wl_afterburner",		V_LENGTH(2, 4)			},	/* off, on, auto */
#endif
	{ "wl_auth",			V_01				},
	{ "wl_rateset",			V_LENGTH(2, 7)			},	/* all, default, 12 */
	{ "wl_rate",			V_RANGE(0, 54 * 1000 * 1000)	},
	{ "wl_mrate",			V_RANGE(0, 54 * 1000 * 1000)	},
	{ "wl_gmode_protection",	V_LENGTH(3, 4)			},	/* off, auto */
	{ "wl_frameburst",		V_ONOFF				},	/* off, on */
	{ "wl_bcn",			V_RANGE(1, 65535)		},
	{ "wl_dtim",			V_RANGE(1, 255)			},
	{ "wl_frag",			V_RANGE(256, 2346)		},
	{ "wl_rts",			V_RANGE(0, 2347)		},
	{ "wl_ap_isolate",		V_01				},
	{ "wl_plcphdr",			V_LENGTH(4, 5)			},	/* long, short */
	{ "wl_antdiv",			V_RANGE(0, 3)			},
	{ "wl_txant",			V_RANGE(0, 3)			},
#ifdef TCONFIG_BCMARM
	{ "wl_txpwr",			V_RANGE(0, 1000)		},
#else
	{ "wl_txpwr",			V_RANGE(0, 400)			},
#endif
	{ "wl_wme",			V_WORD				},	/* auto, off, on */
	{ "wl_wme_no_ack",		V_ONOFF				},	/* off, on */
	{ "wl_wme_apsd",		V_ONOFF				},	/* off, on */
	{ "wl_maxassoc",		V_RANGE(0, 255)			},
	{ "wl_bss_maxassoc",		V_RANGE(0, 255)			},
	{ "wl_distance",		V_LENGTH(0, 5)			},	/* "", 1-99999 */
	{ "wlx_hpamp",			V_01				},
	{ "wlx_hperx",			V_01				},
	{ "wl_reg_mode",		V_LENGTH(1, 3)			},	/* Regulatory: off, h, d */
	{ "wl_mitigation",		V_RANGE(0, 4)			},	/* NON-AC Interference Mitigation Mode (0|1|2|3|4) */
#ifdef CONFIG_BCMWL6
	{ "wl_mitigation_ac",		V_RANGE(0, 7)			},	/* AC Interference Mitigation Mode (bit mask (3 bits), values from 0 to 7) */
#endif
#ifdef TCONFIG_BCMARM
	{ "wl_optimizexbox",		V_01				},	/* Optimize WiFi packet for Xbox; wl driver default setting: ldpc_cap is set to 1 (optimizexbox = 0) */
#endif
	{ "wl_nmode_protection",	V_WORD,				},	/* off, auto */
	{ "wl_nmcsidx",			V_RANGE(-2, 32),		},	/* -2 - 32 */
	{ "wl_obss_coex",		V_01				},
#ifdef TCONFIG_BCMARM
#ifdef TCONFIG_EMF
	{ "wl_igs",			V_01				},	/* BCM: sync with wl_wmf_bss_enable */
	{ "wl_wmf_bss_enable",		V_01				},	/* Wireless Multicast Forwarding Enable/Disable */
	{ "wl_wmf_ucigmp_query",	V_01				},	/* Disable Converting IGMP Query to ucast (default) */
	{ "wl_wmf_mdata_sendup",	V_01				},	/* Disable Sending Multicast Data to host (default) */
	{ "wl_wmf_ucast_upnp",		V_01				},	/* Disable Converting upnp to ucast (default) */
	{ "wl_wmf_igmpq_filter",	V_01				},	/* Disable igmp query filter */
#endif /* TCONFIG_EMF */
	{ "wl_psta_inact",		V_RANGE(0, 3600)		},	/* (Media Bridge) PSTA inactivity timer (wl driver default is: 600 for SDK6 / SDK7 / SDK714) */
	{ "wl_atf",			V_01				},	/* Air Time Fairness support on = 1, off = 0 */
	{ "wl_turbo_qam",		V_RANGE(0, 2)			},	/* turbo qam on = 1 , off = 0, nitro qam = 2 */
	{ "wl_txbf",			V_01				},	/* Explicit Beamforming on = 1 , off = 0 (default: on) */
	{ "wl_txbf_bfr_cap",		V_RANGE(0, 2)			},	/* for Explicit Beamforming on = 1 , off = 0 (default: on - sync with wl_txbf), 2 for mu-mimo case */
	{ "wl_txbf_bfe_cap",		V_RANGE(0, 2)			},	/* for Explicit Beamforming on = 1 , off = 0 (default: on - sync with wl_txbf), 2 for mu-mimo case */
#ifdef TCONFIG_BCM714
	{ "wl_mu_features", 		V_LENGTH(0, 8)			},	/* mu_features=0x8000 when mu-mimo enabled */
	{ "wl_mumimo", 			V_01				},	/* mumimo on = 1, off = 0 */
#endif /* TCONFIG_BCM714 */
	{ "wl_itxbf",			V_01				},	/* Universal/Implicit Beamforming on = 1 , off = 0 (default: off) */
	{ "wl_txbf_imp",		V_01				},	/* for Universal/Implicit Beamforming on = 1 , off = 0 (default: off - sync with wl_itxbf) */
#ifdef TCONFIG_BCMBSD
	{ "smart_connect_x",		V_01				},	/* 0 = off, 1 = on (all-band), 2 = 5 GHz only! (no support, maybe later) */
#endif
#else /* TCONFIG_BCMARM */
	{ "wl_wmf_bss_enable",		V_01				},	/* Wireless Multicast Forwarding Enable/Disable */
#endif /* TCONFIG_BCMARM */

#ifdef TCONFIG_DMZ
/* forward-dmz */
	{ "dmz_enable",			V_01				},
	{ "dmz_ipaddr",			V_LENGTH(0, 15)			},
#ifdef TCONFIG_DMZMAC
	{ "dmz_macaddr",		V_LENGTH(0, 17)			},
#endif
	{ "dmz_sip",			V_LENGTH(0, 512)		},
	{ "dmz_ra",			V_01				},
#endif /* TCONFIG_DMZ */

#ifdef TCONFIG_UPNP
/* forward-upnp */
	{ "upnp_enable",		V_NUM				},
	{ "upnp_secure",		V_01				},
	{ "upnp_port",			V_RANGE(0, 65535)		},
	{ "upnp_ssdp_interval",		V_RANGE(10, 9999)		},
	{ "upnp_min_port_int",		V_PORT				},
	{ "upnp_max_port_int",		V_PORT				},
	{ "upnp_min_port_ext",		V_PORT				},
	{ "upnp_max_port_ext",		V_PORT				},
	{ "upnp_lan",			V_01				},
	{ "upnp_custom",		V_TEXT(0, 2048)			},
#endif /* TCONFIG_UPNP */

/* forward-basic */
	{ "portforward",		V_LENGTH(0, 4096)		},

#ifdef TCONFIG_IPV6
/* forward-basic-ipv6 */
	{ "ipv6_portforward",		V_LENGTH(0, 4096)		},
#endif

/* forward-triggered */
	{ "trigforward",		V_LENGTH(0, 4096)		},

/* access restriction */
	{ "rruleN",			V_RANGE(-1, 99)			},
//	{ "rrule##",			V_LENGTH(0, 2048)		},	/* in save_variables() */

/* admin-access */
	{ "http_enable",		V_01				},
#ifdef TCONFIG_HTTPS
	{ "https_enable",		V_01				},
	{ "https_crt_save",		V_01				},
	{ "https_crt_cn",		V_LENGTH(0, 64)			},
	{ "https_crt_gen",		V_TEMP				},
	{ "https_lanport",		V_PORT				},
	{ "remote_mgt_https",		V_01				},
#endif
	{ "remote_management",		V_01				},
	{ "remote_upgrade",		V_01				},
	{ "http_wanport_bfm",		V_01				},
	{ "http_lanport",		V_PORT				},
#ifndef TOMATO64
	{ "http_lan_listeners",		V_RANGE(0, 7)			},	/* Enable listeners: bit 0 = LAN1, bit 1 = LAN2, bit 2 = LAN3 */
#else
	{ "http_lan_listeners",		V_RANGE(0, 127)			},	/* Enable listeners: bit 0 = LAN1, bit 1 = LAN2, bit 2 = LAN3, bit 3 = LAN4, bit 4 = LAN5, bit 5 = LAN6, bit 6 = LAN7 */
#endif /* TOMATO64 */
#ifdef TCONFIG_IPV6
	{ "http_ipv6",			V_01				},	/* Start httpd on IPv6 interfaces */
#endif
	{ "web_wl_filter",		V_01				},
	{ "web_css",			V_LENGTH(1, 32)			},
#ifdef TCONFIG_ADVTHEMES
	{ "web_adv_scripts",		V_01				},
#endif
	{ "web_dir",			V_LENGTH(1, 32)			},
	{ "ttb_css",			V_LENGTH(0, 128)		},
#ifdef TCONFIG_USB
	{ "ttb_loc",			V_LENGTH(0, 128)		},
	{ "ttb_url",			V_LENGTH(0, 128)		},
#endif
	{ "web_mx",			V_LENGTH(0, 128)		},
	{ "http_wanport",		V_PORT				},
	{ "telnetd_eas",		V_01				},
	{ "telnetd_port",		V_PORT				},
	{ "sshd_eas",			V_01				},
	{ "sshd_pass",			V_01				},
	{ "sshd_port",			V_PORT				},
	{ "sshd_remote",		V_01				},
	{ "sshd_motd",			V_01				},
	{ "sshd_forwarding",		V_01				},
	{ "sshd_rport", 		V_PORT				},
	{ "sshd_authkeys",		V_TEXT(0, 4096)			},
	{ "rmgt_sip",			V_LENGTH(0, 512)		},
	{ "ne_shlimit",			V_TEXT(1, 50)			},
	{ "http_username",		V_LENGTH(0, 32)			},

/* admin-bwm */
	{ "rstats_enable",		V_01				},
	{ "rstats_path",		V_LENGTH(0, 48)			},
	{ "rstats_stime",		V_RANGE(1, 168)			},
	{ "rstats_offset",		V_RANGE(1, 31)			},
	{ "rstats_exclude",		V_LENGTH(0, 64)			},
	{ "rstats_sshut",		V_01				},
	{ "rstats_bak",			V_01				},

/* admin-ipt */
	{ "cstats_enable",		V_01				},
	{ "cstats_path",		V_LENGTH(0, 48)			},
	{ "cstats_stime",		V_RANGE(1, 168)			},
	{ "cstats_offset",		V_RANGE(1, 31)			},
	{ "cstats_labels",		V_RANGE(0, 2)			},
	{ "cstats_exclude",		V_LENGTH(0, 512)		},
	{ "cstats_include",		V_LENGTH(0, 2048)		},
	{ "cstats_all",			V_01				},
	{ "cstats_sshut",		V_01				},
	{ "cstats_bak",			V_01				},

/* admin-buttons */
	{ "sesx_led",			V_RANGE(0, 255)			},	/* amber, white, aoss */
#ifdef TCONFIG_BCMARM
	{ "blink_wl",			V_01				},	/* turn blink on/off for wifi */
	{ "btn_led_mode",		V_01				},	/* Asus RT-AC68 Turbo Mode */
	{ "stealth_mode",		V_01				},
	{ "stealth_iled",		V_01				},
#endif
	{ "sesx_b0",			V_RANGE(0, 5)			},	/* 0-5: toggle wireless, reboot, shutdown, script, usb unmount */
	{ "sesx_b1",			V_RANGE(0, 5)			},	/* " */
	{ "sesx_b2",			V_RANGE(0, 5)			},	/* " */
	{ "sesx_b3",			V_RANGE(0, 5)			},	/* " */
	{ "sesx_script",		V_TEXT(0, 1024)			},
#ifndef TCONFIG_BCMARM
	{ "script_brau",		V_TEXT(0, 1024)			},
#endif

/* admin-debug */
	{ "debug_nocommit",		V_01				},
	{ "debug_cprintf",		V_01				},
	{ "debug_cprintf_file",		V_01				},
	{ "debug_logsegfault",		V_01				},
//	{ "debug_keepfiles",		V_01				},
	{ "debug_ddns",			V_01				},
#ifdef TCONFIG_BCM714
	{ "debug_wlx_shdown",		V_RANGE(0, 7)			},	/* Shutdown wl radio eth1 (bit 0) and/or eth2 (bit 1) and/or eth3 (bit 2)*/
#endif /* TCONFIG_BCM714 */
	{ "debug_norestart",		V_TEXT(0, 128)			},
	{ "console_loglevel",		V_RANGE(1, 8)			},
	{ "t_cafree",			V_01				},
	{ "t_hidelr",			V_01				},
	{ "http_nocache",		V_01				},	/* disable cache in httpd? */

/* admin-sched */
	{ "sch_rboot", 			V_TEXT(0, 64)			},
	{ "sch_rcon", 			V_TEXT(0, 64)			},
	{ "sch_c1",			V_TEXT(0, 64)			},
	{ "sch_c1_cmd",			V_TEXT(0, 2048)			},
	{ "sch_c2",			V_TEXT(0, 64)			},
	{ "sch_c2_cmd",			V_TEXT(0, 2048)			},
	{ "sch_c3",			V_TEXT(0, 64)			},
	{ "sch_c3_cmd",			V_TEXT(0, 2048)			},
	{ "sch_c4",			V_TEXT(0, 64)			},
	{ "sch_c4_cmd",			V_TEXT(0, 2048)			},
	{ "sch_c5",			V_TEXT(0, 64)			},
	{ "sch_c5_cmd",			V_TEXT(0, 2048)			},

/* admin-scripts */
	{ "script_init", 		V_TEXT(0, 4096)			},
	{ "script_shut", 		V_TEXT(0, 4096)			},
	{ "script_fire", 		V_TEXT(0, 8192)			},
	{ "script_wanup", 		V_TEXT(0, 4096)			},
	{ "script_mwanup", 		V_TEXT(0, 4096)			},

/* admin-log */
	{ "log_remote",			V_01				},
	{ "log_remoteip",		V_LENGTH(0, 512)		},
	{ "log_remoteport",		V_PORT				},
	{ "log_file",			V_01				},
	{ "log_file_custom",		V_01				},
	{ "log_file_path",		V_TEXT(0, 4096)			},
	{ "log_file_size",		V_RANGE(0, 99999)		},
	{ "log_file_keep",		V_RANGE(0, 99)			},
	{ "log_limit",			V_RANGE(0, 2400)		},
	{ "log_in",			V_RANGE(0, 3)			},
	{ "log_out",			V_RANGE(0, 3)			},
	{ "log_mark",			V_RANGE(0, 99999)		},
	{ "log_events",			V_TEXT(0, 32)			},	/* "acre,crond,ntp" */
	{ "log_dropdups",		V_01				},	/* drop duplicates? */
	{ "log_min_level",		V_RANGE(1, 8)			},	/* minimum log level */

/* admin-log-webmonitor */
	{ "log_wm",			V_01				},
	{ "log_wmtype",			V_RANGE(0, 2)			},
	{ "log_wmip",			V_LENGTH(0, 512)		},
	{ "log_wmdmax",			V_RANGE(0, 9999)		},
	{ "log_wmsmax",			V_RANGE(0, 9999)		},
	{ "webmon_bkp",			V_01				},
	{ "webmon_dir",			V_LENGTH(0, 256)		},
	{ "webmon_shrink",		V_01				},


/* admin-cifs */
	{ "cifs1",			V_LENGTH(1, 1024)		},
	{ "cifs2",			V_LENGTH(1, 1024)		},

/* admin-jffs2 */
	{ "jffs2_on",			V_01				},
	{ "jffs2_exec",			V_LENGTH(0, 64)			},
	{ "jffs2_format",		V_01				},
	{ "jffs2_auto_unmount",		V_01				},	/* automatically unmount JFFS2 during FW upgrade */

#ifdef TCONFIG_SDHC
/* admin-sdhc */
	{ "mmc_on",			V_01				},
	{ "mmc_cs",			V_RANGE(1, 7)			},	/* GPIO pin */
	{ "mmc_clk",			V_RANGE(1, 7)			},	/* GPIO pin */
	{ "mmc_din",			V_RANGE(1, 7)			},	/* GPIO pin */
	{ "mmc_dout",			V_RANGE(1, 7)			},	/* GPIO pin */
	{ "mmc_fs_partition",		V_RANGE(1, 4)			},	/* partition number in partition table */
	{ "mmc_fs_type",		V_LENGTH(4, 4)			},	/* ext2, ext3, vfat */
	{ "mmc_exec_mount",		V_LENGTH(0, 64)			},
	{ "mmc_exec_umount",		V_LENGTH(0, 64)			},
#endif

/* admin-tomatoanon */
	{ "tomatoanon_enable",		V_01				},
	{ "tomatoanon_notify",		V_01				},
	{ "tomatoanon_id",		V_LENGTH(0, 32)			},

/* nas-usb */
#ifdef TCONFIG_USB
	{ "usb_enable",			V_01				},
	{ "usb_uhci",			V_RANGE(-1, 1)			},	/* -1 - disabled, 0 - off, 1 - on */
	{ "usb_ohci",			V_RANGE(-1, 1)			},
	{ "usb_usb2",			V_RANGE(-1, 1)			},
#ifdef TCONFIG_BCMARM
	{ "usb_usb3",			V_RANGE(-1, 1)			},
#endif
#ifdef TCONFIG_MICROSD
	{ "usb_mmc",			V_RANGE(-1, 1)			},
#endif
	{ "usb_irq_thresh",		V_RANGE(0, 6)			},
	{ "usb_storage",		V_01				},
	{ "usb_printer",		V_01				},
	{ "usb_printer_bidirect",	V_01				},
#ifdef TCONFIG_BCMARM
	{ "usb_fs_ext4",		V_01				},
#else
	{ "usb_fs_ext3",		V_01				},
#endif
	{ "usb_fs_fat",			V_01				},
#ifdef TCONFIG_BCMARM
	{ "usb_fs_exfat",		V_01				},
#endif
#ifdef TCONFIG_NTFS
	{ "usb_fs_ntfs",		V_01				},
#ifdef TCONFIG_BCMARM
	{ "usb_ntfs_driver",		V_LENGTH(0, 10)			},
#endif
#endif /* TCONFIG_NTFS */
#ifdef TCONFIG_UPS
	{ "usb_apcupsd",		V_01				},
	{ "usb_apcupsd_custom",		V_01				},	/* 1 - use custom config file /etc/apcupsd.conf */
#endif
#ifdef TCONFIG_HFS
	{ "usb_fs_hfs",			V_01				},
#ifdef TCONFIG_BCMARM
	{ "usb_hfs_driver",		V_LENGTH(0, 10)			},
#endif
#ifdef TCONFIG_ZFS
	{ "usb_fs_zfs",			V_01				},
	{ "usb_fs_zfs_automount",	V_01				},
	{ "zfs_mount_script",		V_TEXT(0, 2048)			},
#endif
#endif /* TCONFIG_HFS */
	{ "usb_automount",		V_01				},
	{ "script_usbhotplug", 		V_TEXT(0, 2048)			},
	{ "script_usbmount", 		V_TEXT(0, 2048)			},
	{ "script_usbumount", 		V_TEXT(0, 2048)			},
	{ "idle_enable",		V_01				},
#endif /* TCONFIG_USB */

/* nas-ftp */
#ifdef TCONFIG_FTP
	{ "ftp_enable",			V_RANGE(0, 2)			},
	{ "ftp_super",			V_01				},
	{ "ftp_anonymous",		V_RANGE(0, 3)			},
	{ "ftp_dirlist",		V_RANGE(0, 2)			},
	{ "ftp_port",			V_PORT				},
	{ "ftp_max",			V_RANGE(0, 12)			},
	{ "ftp_ipmax",			V_RANGE(0, 12)			},
	{ "ftp_staytimeout",		V_RANGE(0, 65535)		},
	{ "ftp_rate",			V_RANGE(0, 99999)		},
	{ "ftp_anonrate",		V_RANGE(0, 99999)		},
	{ "ftp_anonroot",		V_LENGTH(0, 256)		},
	{ "ftp_pubroot",		V_LENGTH(0, 256)		},
	{ "ftp_pvtroot",		V_LENGTH(0, 256)		},
	{ "ftp_users",			V_LENGTH(0, 4096)		},
	{ "ftp_custom",			V_TEXT(0, 2048)			},
	{ "ftp_sip",			V_LENGTH(0, 512)		},
	{ "ftp_limit",			V_TEXT(1, 50)			},
	{ "ftp_tls",			V_01				},	/* support for basic ftp_tls */
	{ "log_ftp",			V_01				},
#endif

#ifdef TCONFIG_SNMP
	{ "snmp_enable",		V_RANGE(0, 1)			},
	{ "snmp_port",			V_RANGE(1, 65535)		},
	{ "snmp_remote",		V_RANGE(0, 1)			},
	{ "snmp_remote_sip",		V_LENGTH(0, 512)		},
	{ "snmp_location",		V_LENGTH(0, 40)			},
	{ "snmp_contact",		V_LENGTH(0, 40)			},
	{ "snmp_ro",			V_LENGTH(0, 40)			},
	{ "snmp_name",			V_LENGTH(0, 40)			},
	{ "snmp_descr",			V_LENGTH(0, 40)			},
#endif

#ifdef TCONFIG_SAMBASRV
/* nas-samba */
	{ "smbd_enable",		V_RANGE(0, 2)			},
	{ "smbd_wgroup",		V_LENGTH(0, 20)			},
	{ "smbd_master",		V_01				},
	{ "smbd_wins",			V_01				},
	{ "smbd_cpage",			V_LENGTH(0, 4)			},
	{ "smbd_cset",			V_LENGTH(0, 20)			},
	{ "smbd_custom",		V_TEXT(0, 2048)			},
	{ "smbd_autoshare",		V_RANGE(0, 3)			},
	{ "smbd_shares",		V_LENGTH(0, 4096)		},
	{ "smbd_user",			V_LENGTH(0, 50)			},
	{ "smbd_passwd",		V_LENGTH(0, 50)			},
	{ "smbd_ifnames",		V_LENGTH(0, 50)			},
#ifndef TOMATO64
	{ "smbd_protocol",		V_RANGE(0, 2)			},
#else /* TOMATO64 */
	{ "smbd_protocol",		V_RANGE(0, 5)			},
#endif /* TOMATO64 */
#ifdef TCONFIG_GROCTRL
	{ "gro_disable",		V_01				},
#endif
#endif

#ifdef TCONFIG_MEDIA_SERVER
/* nas-media */
	{ "ms_enable",			V_01				},
	{ "ms_dirs",			V_LENGTH(0, 1024)		},
	{ "ms_port",			V_RANGE(0, 65535)		},
	{ "ms_dbdir",			V_LENGTH(0, 256)		},
	{ "ms_ifname",			V_LENGTH(0, 256)		},
	{ "ms_tivo",			V_01				},
	{ "ms_stdlna",			V_01				},
	{ "ms_rescan",			V_01				},
	{ "ms_sas",			V_01				},
	{ "ms_autoscan",		V_01				},
	{ "ms_custom",			V_TEXT(0, 4096)			},
#endif

/* qos */
	{ "qos_enable",			V_01				},
#ifdef TCONFIG_BCMARM
	{ "qos_mode",			V_NUM				},
#endif
	{ "qos_ack",			V_01				},
	{ "qos_syn",			V_01				},
	{ "qos_fin",			V_01				},
	{ "qos_rst",			V_01				},
	{ "qos_icmp",			V_01				},
	{ "qos_udp",			V_01				},
	{ "qos_reset",			V_01				},
#ifdef TCONFIG_BCMARM
	{ "qos_pfifo",			V_NUM				},
	{ "qos_classify",		V_01				},
	{ "qos_stats",			V_01				},
	{ "qos_cake_prio_mode",		V_NUM				},
	{ "qos_cake_wash",		V_01				},
#else
	{ "qos_pfifo",			V_01				},
#endif
	{ "wan_qos_obw",		V_RANGE(10, 99999999)		},
	{ "wan_qos_ibw",		V_RANGE(10, 99999999)		},
	{ "wan_qos_overhead",		V_RANGE(-127, 128)		},
#ifdef TCONFIG_BCMARM
	{ "wan_qos_encap",		V_NUM				},
#endif
	{ "qos_irates",			V_LENGTH(0, 256)		},
	{ "qos_orates",			V_LENGTH(0, 256)		},
	{ "qos_orules",			V_LENGTH(0, 4096)		},
	{ "qos_default",		V_RANGE(0, 9)			},
	{ "qos_classnames",		V_LENGTH(10, 128)		},
	{ "ne_vegas",			V_01				},
	{ "ne_valpha",			V_NUM				},
	{ "ne_vbeta",			V_NUM				},
	{ "ne_vgamma",			V_NUM				},

/* bwlimit */
	{ "bwl_enable",			V_01				},
	{ "bwl_rules",			V_LENGTH(0, 4096)		},
	{ "bwl_lan_enable",		V_01				},
	{ "bwl_lan_dlc",		V_RANGE(0, 99999999)		},
	{ "bwl_lan_ulc",		V_RANGE(0, 99999999)		},
	{ "bwl_lan_dlr",		V_RANGE(0, 99999999)		},
	{ "bwl_lan_ulr",		V_RANGE(0, 99999999)		},
	{ "bwl_lan_tcp",		V_RANGE(0, 1000)		},
	{ "bwl_lan_udp",		V_RANGE(0, 100)			},
	{ "bwl_lan_prio",		V_RANGE(0, 5)			},

#ifdef TOMATO64
/* bandwidth quotas */
	{ "quota_enable",		V_01				},
	{ "quota_rules",		V_LENGTH(0, 8192)		},
	{ "quota_nextid",		V_NUM				},
	{ "quota_path",			V_LENGTH(0, 48)			},
	{ "quota_stime",		V_RANGE(1, 24)			},
#endif /* TOMATO64 */

#ifdef TCONFIG_BT
/* nas-transmission */
	{ "bt_enable",			V_01				},
	{ "bt_binary",			V_LENGTH(0, 50)			},
	{ "bt_binary_custom",		V_LENGTH(0, 50)			},
	{ "bt_custom",			V_TEXT(0, 2048)			},
	{ "bt_port",			V_PORT				},
	{ "bt_dir",			V_LENGTH(0, 50)			},
	{ "bt_settings",		V_LENGTH(0, 50)			},
	{ "bt_settings_custom",		V_LENGTH(0, 50)			},
	{ "bt_incomplete",		V_01				},
	{ "bt_autoadd",			V_01				},
	{ "bt_rpc_enable",		V_01				},
	{ "bt_rpc_wan",			V_01				},
	{ "bt_auth",			V_01				},
	{ "bt_login",			V_LENGTH(0, 50)			},
	{ "bt_password",		V_LENGTH(0, 50)			},
	{ "bt_port_gui",		V_PORT				},
	{ "bt_dl_enable",		V_01				},
	{ "bt_ul_enable",		V_01				},
	{ "bt_dl",			V_RANGE(0, 999999)		},
	{ "bt_ul",			V_RANGE(0, 999999)		},
	{ "bt_peer_limit_global",	V_RANGE(10, 1000)		},
	{ "bt_peer_limit_per_torrent",	V_RANGE(1, 200)			},
	{ "bt_ul_slot_per_torrent",	V_RANGE(1, 50)			},
	{ "bt_ratio_enable",		V_01				},
	{ "bt_ratio",			V_LENGTH(0, 999999)		},
	{ "bt_ratio_idle_enable",	V_01				},
	{ "bt_ratio_idle",		V_RANGE(1, 55)			},
	{ "bt_dht",			V_01				},
	{ "bt_pex",			V_01				},
	{ "bt_lpd",			V_01				},
	{ "bt_utp",			V_01				},
	{ "bt_blocklist",		V_01				},
	{ "bt_blocklist_url",		V_LENGTH(0, 256)		},
	{ "bt_sleep",			V_RANGE(1, 60)			},
	{ "bt_check_time",		V_RANGE(0, 55)			},
	{ "bt_dl_queue_enable",		V_01				},
	{ "bt_dl_queue_size",		V_RANGE(1, 30)			},
	{ "bt_ul_queue_enable",		V_01				},
	{ "bt_ul_queue_size",		V_RANGE(1, 30)			},
	{ "bt_message",			V_RANGE(0, 3)			},
	{ "bt_log",			V_01				},
	{ "bt_log_path",		V_LENGTH(0, 50)			},
#endif

#ifdef TCONFIG_NFS
	{ "nfs_enable",			V_01				},
	{ "nfs_enable_v2",		V_01				},
	{ "nfs_exports",		V_LENGTH(0, 4096)		},
#endif

/* splashd */
#ifdef TCONFIG_NOCAT
	{ "NC_enable",			V_01				},
	{ "NC_Verbosity",		V_RANGE(0, 10)			},
	{ "NC_GatewayName",		V_LENGTH(0, 255)		},
	{ "NC_GatewayPort",		V_PORT				},
	{ "NC_ForcedRedirect",		V_01				},
	{ "NC_HomePage",		V_LENGTH(0, 255)		},
	{ "NC_DocumentRoot",		V_LENGTH(0, 255)		},
	{ "NC_SplashURL",		V_LENGTH(0, 255)		},
	{ "NC_LoginTimeout",		V_RANGE(0, 86400000)		},
	{ "NC_IdleTimeout",		V_RANGE(0, 86400000)		},
	{ "NC_MaxMissedARP",		V_RANGE(0, 10)			},
	{ "NC_PeerChecktimeout",	V_RANGE(0, 60)			},
	{ "NC_ExcludePorts",		V_LENGTH(0, 255)		},
	{ "NC_IncludePorts",		V_LENGTH(0, 255)		},
	{ "NC_AllowedWebHosts",		V_LENGTH(0, 255)		},
	{ "NC_MACWhiteList",		V_LENGTH(0, 255)		},
	{ "NC_SplashFile",		V_LENGTH(0, 8192)		},
	{ "NC_BridgeLAN",		V_LENGTH(0, 50)			},
#endif

/* web-nginx */
#ifdef TCONFIG_NGINX
	{ "nginx_enable",		V_01				},	/* NGinX enabled */
	{ "nginx_php",			V_01				},	/* PHP enabled */
	{ "nginx_keepconf",		V_01				},	/* NGinX configuration files overwrite flag */
	{ "nginx_docroot",		V_LENGTH(0, 255)		},	/* root files path */
	{ "nginx_port",			V_PORT				},	/* listening port */
	{ "nginx_fqdn",			V_LENGTH(0, 255)		},	/* server name */
	{ "nginx_upload",		V_LENGTH(1, 1000)		},	/* upload file size limit */
	{ "nginx_remote",		V_01				},
	{ "nginx_priority",		V_LENGTH(0, 255)		},	/* server priority */
	{ "nginx_custom",		V_TEXT(0, 4096)			},	/* user window to add parameters to nginx.conf */
	{ "nginx_httpcustom",		V_TEXT(0, 4096)			},	/* user window to add parameters to nginx.conf */
	{ "nginx_servercustom",		V_TEXT(0, 4096)			},	/* user window to add parameters to nginx.conf */
	{ "nginx_phpconf",		V_TEXT(0, 4096)			},	/* user window to add parameters to php.ini */
#ifdef TCONFIG_BCMARM
	{ "nginx_phpfpmconf",		V_TEXT(0, 4096)			},	/* user window to add parameters to php-fpm.conf */
#endif
	{ "nginx_user",			V_LENGTH(0, 255)		},	/* user used to start nginx and spawn-fcgi/php-fpm */
	{ "nginx_override",		V_01				},	/* use user config */
	{ "nginx_overridefile",		V_TEXT(0, 4096)			},	/* path/to/user/nginx.conf */
	{ "nginx_h5aisupport",		V_01				},	/* enable h5ai support */
	{ "nginx_sleep",		V_RANGE(1, 60)			},	/* delay at startup */

/* web-mysql */
	{ "mysql_enable",		V_01				},
	{ "mysql_sleep",		V_RANGE(1, 60)			},
	{ "mysql_check_time",		V_RANGE(0, 55)			},
	{ "mysql_binary",		V_LENGTH(0, 50)			},
	{ "mysql_binary_custom",	V_LENGTH(0, 50)			},
	{ "mysql_usb_enable",		V_01				},
	{ "mysql_dlroot",		V_LENGTH(0, 50)			},
	{ "mysql_datadir",		V_LENGTH(0, 64)			},
	{ "mysql_tmpdir",		V_LENGTH(0, 64)			},
	{ "mysql_server_custom",	V_TEXT(0, 1024)			},
	{ "mysql_port",			V_PORT				},
	{ "mysql_allow_anyhost",	V_01				},
	{ "mysql_init_rootpass",	V_01				},
	{ "mysql_username",		V_TEXT(0, 50)			},	/* mysqladmin username */
	{ "mysql_passwd",		V_TEXT(0, 50)			},	/* mysqladmin password */
	{ "mysql_key_buffer",		V_RANGE(0, 1024)		},	/* MB */
	{ "mysql_max_allowed_packet", 	V_RANGE(0, 1024)		},	/* MB */
	{ "mysql_thread_stack",		V_RANGE(0, 1024000)		},	/* KB */
	{ "mysql_thread_cache_size",	V_RANGE(0, 999999)		},
	{ "mysql_init_priv",		V_01				},
	{ "mysql_table_open_cache",	V_RANGE(1, 999999)		},
	{ "mysql_sort_buffer_size",	V_RANGE(0, 1024000)		},	/* KB */
	{ "mysql_read_buffer_size",	V_RANGE(0, 1024000)		},	/* KB */
	{ "mysql_query_cache_size",	V_RANGE(0, 1024)		},	/* MB */
	{ "mysql_read_rnd_buffer_size",	V_RANGE(0, 1024000)		},	/* KB */
	{ "mysql_net_buffer_length",	V_RANGE(0, 1024)		},	/* KB */
	{ "mysql_max_connections",	V_RANGE(0, 999999) 		},
#endif

#ifdef TCONFIG_OPENVPN
/* openvpn */
	{ "vpns_eas",			V_NONE				},
	{ "vpns_dns",			V_NONE				},
	{ "vpnc_eas",			V_NONE				},
#endif /* TCONFIG_OPENVPN */

#ifdef TCONFIG_PPTPD
/* pptp-server */
	{ "pptpd_enable",		V_01				},
	{ "pptpd_remoteip",		V_TEXT(0, 24)			},
	{ "pptpd_forcemppe",		V_01				},
	{ "pptpd_users",		V_TEXT(0, 67*16)		},
	{ "pptpd_broadcast",		V_TEXT(0, 8)			},
	{ "pptpd_dns1",			V_TEXT(0, 15)			},
	{ "pptpd_dns2",			V_TEXT(0, 15)			},
	{ "pptpd_wins1",		V_TEXT(0, 15)			},
	{ "pptpd_wins2",		V_TEXT(0, 15)			},
	{ "pptpd_mtu",			V_RANGE(576, 1500)		},
	{ "pptpd_mru",			V_RANGE(576, 1500)		},
	{ "pptpd_custom",		V_TEXT(0, 2048)			},
#endif

#ifdef TCONFIG_TINC
	{"tinc_enable",			V_RANGE(0, 1)			},
	{"tinc_name",			V_LENGTH(0, 30)			},
	{"tinc_devicetype",		V_TEXT(3, 3)			},	/* tun, tap */
	{"tinc_mode",			V_TEXT(3, 6)			},	/* switch, hub */
	{"tinc_vpn_netmask",		V_IP				},
	{"tinc_private_rsa",		V_NONE				},
	{"tinc_private_ed25519",	V_NONE				},
	{"tinc_custom",			V_NONE				},
	{"tinc_hosts",			V_NONE				},
	{"tinc_manual_firewall",	V_RANGE(0, 2)			},
	{"tinc_manual_tinc_up",		V_RANGE(0, 1)			},
	{"tinc_poll",			V_RANGE(0, 1440)		},
	/* scripts */
	{"tinc_tinc_up",		V_NONE				},
	{"tinc_tinc_down",		V_NONE				},
	{"tinc_host_up",		V_NONE				},
	{"tinc_host_down",		V_NONE				},
	{"tinc_subnet_up",		V_NONE				},
	{"tinc_subnet_down",		V_NONE				},
	{"tinc_firewall",		V_NONE				},
#endif

#ifdef TCONFIG_TOR
	{ "tor_enable",			V_01				},
	{ "tor_solve_only",		V_01				},
	{ "tor_socksport",		V_RANGE(1, 65535)		},
	{ "tor_transport",		V_RANGE(1, 65535)		},
	{ "tor_dnsport",		V_RANGE(1, 65535)		},
	{ "tor_ctrlport",		V_RANGE(1, 65535)		},
	{ "tor_datadir",		V_TEXT(0, 24)			},
	{ "tor_iface",			V_LENGTH(0, 50)			},
	{ "tor_users",			V_LENGTH(0, 4096)		},
	{ "tor_ports",			V_LENGTH(0, 50)			},
	{ "tor_ports_custom",		V_LENGTH(0, 4096)		},
	{ "tor_custom",			V_TEXT(0, 2048)			},
#endif

#ifdef TCONFIG_PPTPD
	{ "pptpc_eas",			V_01				},
	{ "pptpc_usewan",		V_TEXT(0, 5)			},
	{ "pptpc_peerdns",		V_RANGE(0, 2)			},
	{ "pptpc_mtuenable",		V_01				},
	{ "pptpc_mtu",			V_RANGE(576, 1500)		},
	{ "pptpc_mruenable",		V_01				},
	{ "pptpc_mru",			V_RANGE(576, 1500)		},
	{ "pptpc_nat",			V_01				},
	{ "pptpc_srvip",		V_NONE				},
	{ "pptpc_srvsub",		V_IP				},
	{ "pptpc_srvsubmsk",		V_IP				},
	{ "pptpc_username",		V_TEXT(0, 50)			},
	{ "pptpc_passwd",		V_TEXT(0, 50)			},
	{ "pptpc_crypt",		V_RANGE(0, 3)			},
	{ "pptpc_custom",		V_NONE				},
	{ "pptpc_dfltroute",		V_01				},
	{ "pptpc_stateless",		V_01				},
	{ "pptpd_chap",			V_RANGE(0, 2)			},
#endif

#ifdef TCONFIG_WIREGUARD
/* wireguard */
	{ "wg_adns",			V_NONE				},
#endif /* TCONFIG_WIREGUARD */
#if MWAN_MAX >= 2
 WAN_BLOCK(2)
#endif
#if MWAN_MAX >= 3
 WAN_BLOCK(3)
#endif
#if MWAN_MAX >= 4
 WAN_BLOCK(4)
#endif
#if MWAN_MAX >= 5
 WAN_BLOCK(5)
#endif
#if MWAN_MAX >= 6
 WAN_BLOCK(6)
#endif
#if MWAN_MAX >= 7
 WAN_BLOCK(7)
#endif
#if MWAN_MAX >= 8
 WAN_BLOCK(8)
#endif
#if BRIDGE_COUNT >= 2
 BRIDGE_BLOCK(1)
#endif
#if BRIDGE_COUNT >= 3
 BRIDGE_BLOCK(2)
#endif
#if BRIDGE_COUNT >= 4
 BRIDGE_BLOCK(3)
#endif
#if BRIDGE_COUNT >= 5
 BRIDGE_BLOCK(4)
#endif
#if BRIDGE_COUNT >= 6
 BRIDGE_BLOCK(5)
#endif
#if BRIDGE_COUNT >= 7
 BRIDGE_BLOCK(6)
#endif
#if BRIDGE_COUNT >= 8
 BRIDGE_BLOCK(7)
#endif
#if BRIDGE_COUNT >= 9
 BRIDGE_BLOCK(8)
#endif
#if BRIDGE_COUNT >= 10
 BRIDGE_BLOCK(9)
#endif
#if BRIDGE_COUNT >= 11
 BRIDGE_BLOCK(10)
#endif
#if BRIDGE_COUNT >= 12
 BRIDGE_BLOCK(11)
#endif
#if BRIDGE_COUNT >= 13
 BRIDGE_BLOCK(12)
#endif
#if BRIDGE_COUNT >= 14
 BRIDGE_BLOCK(13)
#endif
#if BRIDGE_COUNT >= 15
 BRIDGE_BLOCK(14)
#endif
#if BRIDGE_COUNT >= 16
 BRIDGE_BLOCK(15)
#endif
#ifdef TCONFIG_OPENVPN
 #if OVPN_CLIENT_COUNT >= 1
  OVPNC_BLOCK(1)
 #endif
 #if OVPN_CLIENT_COUNT >= 2
  OVPNC_BLOCK(2)
 #endif
 #if OVPN_CLIENT_COUNT >= 3
  OVPNC_BLOCK(3)
 #endif
 #if OVPN_CLIENT_COUNT >= 4
  OVPNC_BLOCK(4)
 #endif
 #if OVPN_CLIENT_COUNT >= 5
  OVPNC_BLOCK(5)
 #endif
 #if OVPN_CLIENT_COUNT >= 6
  OVPNC_BLOCK(6)
 #endif
 #if OVPN_CLIENT_COUNT >= 7
  OVPNC_BLOCK(7)
 #endif
 #if OVPN_CLIENT_COUNT >= 8
  OVPNC_BLOCK(8)
 #endif
 #if OVPN_CLIENT_COUNT >= 9
  OVPNC_BLOCK(9)
 #endif
 #if OVPN_CLIENT_COUNT >= 10
  OVPNC_BLOCK(10)
 #endif
 #if OVPN_SERVER_COUNT >= 1
  OVPNS_BLOCK(1)
 #endif
 #if OVPN_SERVER_COUNT >= 2
  OVPNS_BLOCK(2)
 #endif
 #if OVPN_SERVER_COUNT >= 3
  OVPNS_BLOCK(3)
 #endif
 #if OVPN_SERVER_COUNT >= 4
  OVPNS_BLOCK(4)
 #endif
 #if OVPN_SERVER_COUNT >= 5
  OVPNS_BLOCK(5)
 #endif
 #if OVPN_SERVER_COUNT >= 6
  OVPNS_BLOCK(6)
 #endif
#endif /* TCONFIG_OPENVPN */
#ifdef TCONFIG_WIREGUARD
 #if WG_INTERFACE_COUNT >= 1
  WG_BLOCK(0)
 #endif
 #if WG_INTERFACE_COUNT >= 2
  WG_BLOCK(1)
 #endif
 #if WG_INTERFACE_COUNT >= 3
  WG_BLOCK(2)
 #endif
 #if WG_INTERFACE_COUNT >= 4
  WG_BLOCK(3)
 #endif
 #if WG_INTERFACE_COUNT >= 5
  WG_BLOCK(4)
 #endif
 #if WG_INTERFACE_COUNT >= 6
  WG_BLOCK(5)
 #endif
 #if WG_INTERFACE_COUNT >= 7
  WG_BLOCK(6)
 #endif
 #if WG_INTERFACE_COUNT >= 8
  WG_BLOCK(7)
 #endif
#endif /* TCONFIG_WIREGUARD */

#ifdef TOMATO64
	{"wifi_sta_list",		V_NONE				},	/* Wireless Station Mode */
	{"wifi_phy_count",		V_RANGE(0, 10)			},	/* Number of WiFi PHYs detected (set by wlconfig) */
	{"wifi_phy_count_expected",	V_RANGE(0, 10)			},	/* Expected WiFi PHYs for this device (constant) */
	{"wifi_vht_2g",			V_01				},	/* mt76: VHT (256-QAM) rates on 2.4 GHz, needs reboot */
#ifdef TOMATO64_BCM53XX
	{"bcm53xx_wifi",		V_LENGTH(2, 3)			},	/* wl, b43: driver for the built-in radios, needs reboot */
#endif /* TOMATO64_BCM53XX */
#ifdef TOMATO64_BE14000
	{"panel_pages",			V_LENGTH(0, 256)		},	/* Front panel: page names, in swipe order */
	{"panel_auto_lock",		V_RANGE(0, 30)			},	/* minutes; 0 never goes idle */
	{"panel_idle_mode",		V_TEXT(2, 5)			},	/* on, blank */
	{"panel_brightness",		V_RANGE(10, 100)		},
	{"panel_background",		V_RANGE(0, 8)			},
	{"panel_list_opacity",		V_RANGE(0, 100)			},
	{"panel_clock_24h",		V_01				},
	{"panel_temp_unit",		V_TEXT(1, 1)			},	/* c, f */
	{"panel_scroll",		V_01				},
	{"panel_test_pages",		V_01				},
	{"panel_pin",			V_LENGTH(0, 6)			},
	{"panel_latitude",		V_LENGTH(0, 12)			},
	{"panel_longitude",		V_LENGTH(0, 12)			},
#endif /* TOMATO64_BE14000 */

#if WIFI_PHY_COUNT >= 1
 WIFI_BLOCK(0)
#endif
#if WIFI_PHY_COUNT >= 2
 WIFI_BLOCK(1)
#endif
#if WIFI_PHY_COUNT >= 3
 WIFI_BLOCK(2)
#endif

	{"flow_offloading",		V_RANGE(0, 2)			},
	{"wed_offloading",		V_RANGE(0, 1)			},
	{"bridger_enable",		V_01				},
#ifdef TOMATO64_HAS_MT7996APP
	{"mt7996app_enable",		V_01				},
	{"mt7996app_history",		V_LENGTH(0, 128)		},
#endif /* TOMATO64_HAS_MT7996APP */
	{"packet_steering",		V_RANGE(0, 2)			},
	{"steering_flows",		V_NONE				},
	{"steering_flows_custom",	V_RANGE(0, 99999)		},
#ifdef TOMATO64_HAS_BONDING
	{"bond_list",			V_LENGTH(0, 512)		},	/* Advanced > Bonding */
	{"bond_steering",		V_01				},
#endif /* TOMATO64_HAS_BONDING */

	{ "port0_label",		V_LENGTH(0, 20)			},
	{ "port1_label",		V_LENGTH(0, 20)			},
	{ "port2_label",		V_LENGTH(0, 20)			},
	{ "port3_label",		V_LENGTH(0, 20)			},
	{ "port4_label",		V_LENGTH(0, 20)			},
	{ "port5_label",		V_LENGTH(0, 20)			},
	{ "port6_label",		V_LENGTH(0, 20)			},
	{ "port7_label",		V_LENGTH(0, 20)			},
	{ "port8_label",		V_LENGTH(0, 20)			},
	{ "port9_label",		V_LENGTH(0, 20)			},

#ifdef TOMATO64_HAS_FAN
	{ "fan_mode",			V_01				},
	{ "fan_pwm",			V_LENGTH(0, 256)		},	/* bare number, or "hwmonX:N=duty" list */
	{ "fan_trips",			V_LENGTH(0, 512)		},
	{ "fan_curve",			V_LENGTH(0, 1024)		},
#endif /* TOMATO64_HAS_FAN */

#ifdef TCONFIG_DOCKER
	{ "docker_enable",		V_01				},
	{ "docker_storage",		V_RANGE(0, 1)			},
	{ "docker_uuid",		V_LENGTH(0, 40)			},
	{ "docker_pool",		V_LENGTH(9, 18)			},
	{ "docker_bip",			V_LENGTH(9, 18)			},
	{ "docker_stacks",		V_LENGTH(0, 2048)		},
	{ "docker_up_timeout",		V_RANGE(30, 1800)		},
	{ "docker_late_delay",		V_RANGE(0, 600)			},
	{ "docker_access",		V_LENGTH(0, 4096)		},
	{ "docker_access_def",		V_LENGTH(0, 64)			},
	{ "docker_expose",		V_LENGTH(0, 8192)		},
	{ "docker_expose_def",		V_LENGTH(0, 64)			},
#endif /* TCONFIG_DOCKER */

#endif /* TOMATO64 */

	{ NULL }
};

void exec_service(const char *action)
{
	int i;

	logmsg(LOG_DEBUG, "*** [tomato] %s: exec_service: %s", __FUNCTION__, action);

	i = 10;
	while ((!nvram_match("action_service", "")) && (i-- > 0)) {
		logmsg(LOG_DEBUG, "*** [tomato] %s: waiting before %d", __FUNCTION__, i);
		sleep(1);
	}

	nvram_set("action_service", action);
	kill(1, SIGUSR1);

	i = 3;
	while ((nvram_match("action_service", (char *)action)) && (i-- > 0)) {
		logmsg(LOG_DEBUG, "*** [tomato] %s: waiting after %d", __FUNCTION__, i);
		sleep(1);
	}

/*
	if (atoi(webcgi_safeget("_service_wait", ""))) {
		i = 10;
		while ((nvram_match("action_service", (char *)action)) && (i-- > 0))  {
			logmsg(LOG_DEBUG, "*** [tomato] %s: waiting after %d", __FUNCTION__, i);
			sleep(1);
		}
	}
*/
}

static void wi_generic_noid(char *url, int len, char *boundary)
{
	if (post == 1) {
		if (len >= (32 * 1024)) {
			logmsg(LOG_WARNING, "POST length exceeded maximum allowed");
			exit(1);
		}

		if (post_buf) free(post_buf);
		if ((post_buf = malloc(len + 1)) == NULL) {
			logmsg(LOG_CRIT, "Unable to allocate post buffer");
			exit(1);
		}

		if (web_read_x(post_buf, len) < 0)
			exit(1);

		post_buf[len] = 0;
		webcgi_init(post_buf);
	}
}

void wi_generic(char *url, int len, char *boundary)
{
	wi_generic_noid(url, len, boundary);
	check_id(url);
}

static void wi_cgi_bin(char *url, int len, char *boundary)
{
	/* Check the query token before reading the raw CGI request body */
	check_id(url);

	/* The shell wrapper uses this relative path as a command name */
	if (url[strspn(url, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._/-")]) {
		send_error(400, NULL, NULL);
		exit(1);
	}

	if (post_buf)
		free(post_buf);

	post_buf = NULL;

	if (post) {
		if (len >= (128 * 1024)) {
			logmsg(LOG_WARNING, "POST length exceeded maximum allowed");
			exit(1);
		}

		if (len > 0) {
			if ((post_buf = malloc(len + 1)) == NULL) {
				logmsg(LOG_CRIT, "Unable to allocate post buffer");
				exit(1);
			}
			if (web_read_x(post_buf, len) < 0)
				exit(1);

			post_buf[len] = 0;
		}
	}
}

#ifdef TCONFIG_TERMLIB
static void _execute_command(char *url, char *command, char *query, char *working_dir, wofilter_t wof)
#else
static void _execute_command(char *url, char *command, char *query, wofilter_t wof)
#endif
{
	char webExecFile[]  = "/tmp/.wxXXXXXX";
	char webQueryFile[] = "/tmp/.wqXXXXXX";
	char cmd[sizeof(webExecFile) + 10];
	FILE *f;
	int fe = -1, fq = -1;

	/* create temporary script file */
	if ((fe = mkstemp(webExecFile)) < 0)
		exit(1);

	/* prevent fd leak into exec (extra safety) */
	fcntl(fe, F_SETFD, FD_CLOEXEC);

	if (query) {
		if ((fq = mkstemp(webQueryFile)) < 0) {
			close(fe);
			unlink(webExecFile);
			exit(1);
		}
		fcntl(fq, F_SETFD, FD_CLOEXEC);
	}

	/* write shell wrapper script */
	if ((f = fdopen(fe, "wb"))) {
		fprintf(f,
			"#!/bin/sh\n"
			"export REQUEST_METHOD=\"%s\"\n"
			"export PATH=%s\n"
			". /etc/profile\n"
#ifdef TCONFIG_TERMLIB
			"cd %s\n"
#endif
			"%s%s %s%s\n",
			post ? "POST" : "GET", getenv("PATH"),
#ifdef TCONFIG_TERMLIB
			working_dir,
#endif
			command ? "" : "./", command ? command : url,
			query ? "<" : "", query ? webQueryFile : "");

		fclose(f);   /* also closes fe */
		fe = -1;
	}
	else {
		close(fe);
		unlink(webExecFile);
		if (query) {
			close(fq);
			unlink(webQueryFile);
		}

		exit(1);
	}

	/* make script executable */
	chmod(webExecFile, 0700);

	/* write query data if present */
	if (query) {
		if ((f = fdopen(fq, "wb"))) {
			fprintf(f, "%s\n", query);
			fclose(f);   /* closes fq */
			fq = -1;
		}
		else {
			unlink(webExecFile);
			close(fq);
			unlink(webQueryFile);
			exit(1);
		}
	}

	/*
	 * execute script via shell
	 * NOTE: do NOT change to execvp(argv) – UI depends on full shell semantics
	 */
	snprintf(cmd, sizeof(cmd), "%s 2>&1", webExecFile);
	web_pipecmd(cmd, wof);

	/* cleanup temp files */
	unlink(webExecFile);
	if (query)
		unlink(webQueryFile);
}

static void wo_cgi_bin(char *url)
{
	if (!header_sent) send_header(200, NULL, mime_html, 0);
#ifdef TCONFIG_TERMLIB
	_execute_command(url, NULL, post_buf, "/www", WOF_NONE);
#else
	_execute_command(url, NULL, post_buf, WOF_NONE);
#endif
	if (post_buf) {
		free(post_buf);
		post_buf = NULL;
	}
}

static void wo_shell(char *url)
{
#ifdef TCONFIG_TERMLIB
	if (atoi(webcgi_safeget("nojs", "0")))
		_execute_command(NULL, webcgi_get("command"), NULL, webcgi_safeget("working_dir", "/www"), WOF_NONE);
	else {
		web_puts("\ncmdresult = '");
		_execute_command(NULL, webcgi_get("command"), NULL, "/www", WOF_JAVASCRIPT);
		web_puts("';");
	}
#else
	web_puts("\ncmdresult = '");
	_execute_command(NULL, webcgi_get("command"), NULL, WOF_JAVASCRIPT);
	web_puts("';");
#endif
}

static void wo_cfe(char *url)
{
	do_file(MTD_DEV(0ro));
}

static void wo_nvram(char *url)
{
	web_pipecmd("nvram show", WOF_NONE);
}

#ifdef TCONFIG_TINC
static void wo_tinc_topology(char *url)
{
	web_pipecmd("/usr/sbin/tinc dump topology && echo .", WOF_NONE);
}
#endif

static void wo_iptables(char *url)
{
	web_pipecmd("iptables -nvL; echo; iptables -t nat -nvL; echo; iptables -t mangle -nvL", WOF_NONE);
}

#ifdef TCONFIG_IPV6
static void wo_ip6tables(char *url)
{
	web_pipecmd("ip6tables -nvL; echo; ip6tables -t mangle -nvL", WOF_NONE);
}
#endif

/*
static void wo_spin(char *url)
{
	char s[64];

	strlcpy(s, nvram_safe_get("web_css"), sizeof(s));
	strlcat(s, "_spin.gif", sizeof(s));
	if (f_exists(s))
		do_file(s);
	else
		do_file("_spin.gif");
}
*/

void common_redirect(void)
{
	if (atoi(webcgi_safeget("_ajax", ""))) {
		send_header(200, NULL, mime_html, 0);
		web_puts("OK");
	}
	else
		redirect(webcgi_safeget("_redirect", "/"));
}

static void asp_css(int argc, char **argv)
{
	const char *css = nvram_safe_get("web_css");
	const char *ttb = nvram_safe_get("ttb_css");
	int c = strcmp(css, "tomato") != 0;

#ifdef TCONFIG_ADVTHEMES
	if (argc == 0) {
#endif
		if (nvram_match("web_css", "online"))
			web_printf("<link rel=\"stylesheet\" type=\"text/css\" href=\"ext/%s.css?rel=%s\">", ttb, tomato_shortver);
		else {
			if (c) {
				if (nvram_get_int("g_upgrade"))
					web_printf("<link rel=\"stylesheet\" type=\"text/css\" href=\"%s.css\">", css);
				else
					web_printf("<link rel=\"stylesheet\" type=\"text/css\" href=\"%s.css?rel=%s\">", css, tomato_shortver);
			}
		}
#ifdef TCONFIG_ADVTHEMES
	}
	else {
		if ((strncmp(argv[0], "svg-css", 7) == 0) && c)
			web_printf("<?xml-stylesheet type=\"text/css\" href=\"%s.css\" ?>", css); /* css for bwm-graph.svg */

		if ((strncmp(argv[0], "svg-js", 6) == 0) && (nvram_get_int("web_adv_scripts"))) /* special case, outer JS file for bwm-graph.svg */
			web_printf("<script href=\"resize-charts.js\" />");
	}
#endif
}

#ifdef TOMATO64
/* Emit the active CSS inline in a <style> block instead of linking to it */
static void asp_inline_css(int argc, char **argv)
{
	const char *css = nvram_safe_get("web_css");
	char path[64];

	web_puts("<style>");

	/* base stylesheet */
	if (!web_putfile("/tmp/tomato.css", WOF_NONE))
		web_putfile("/www/tomato.css", WOF_NONE);

	/* active theme: skip default "tomato" and the remote "online" theme;
	 * reject names with path separators/dots as a guard for the file read */
	if (strcmp(css, "tomato") != 0 && strcmp(css, "online") != 0 && !strpbrk(css, "/.")) {
		snprintf(path, sizeof(path), "/tmp/%s.css", css);
		if (!web_putfile(path, WOF_NONE)) {
			snprintf(path, sizeof(path), "/www/%s.css", css);
			web_putfile(path, WOF_NONE);
		}
	}

	web_puts("</style>");
}

/* Emit the favicon inline as a data: URI instead of letting the browser fetch */
static void asp_inline_favicon(int argc, char **argv)
{
	unsigned char raw[16384];
	char *b64;
	int n, elen;

	if ((n = f_read("/tmp/favicon.ico", raw, sizeof(raw))) <= 0)
		n = f_read("/www/favicon.ico", raw, sizeof(raw));

	if (n > 0 && (b64 = malloc(base64_encoded_len(n) + 1)) != NULL) {
		elen = base64_encode(raw, b64, n);
		b64[elen] = '\0';
		web_puts("<link rel=\"icon\" type=\"image/png\" href=\"data:image/png;base64,");
		web_puts(b64);
		web_puts("\">");
		free(b64);
	}
	else
		web_puts("<link rel=\"icon\" href=\"data:,\">");
}

/*
 * Emit spin.svg as a data: URI for an <img src>, so the reboot pages show it
 * even when httpd is gone before the browser would fetch it separately
 */
static void asp_inline_spinner(int argc, char **argv)
{
	unsigned char raw[4096];
	char *b64;
	int n, elen;

	if ((n = f_read("/tmp/spin.svg", raw, sizeof(raw))) <= 0)
		n = f_read("/www/spin.svg", raw, sizeof(raw));

	if (n > 0 && (b64 = malloc(base64_encoded_len(n) + 1)) != NULL) {
		elen = base64_encode(raw, b64, n);
		b64[elen] = '\0';
		web_puts("data:image/svg+xml;base64,");
		web_puts(b64);
		free(b64);
	}
	else
		web_puts("spin.svg");
}
#endif /* TOMATO64 */

#if defined(TCONFIG_BCMARM) || defined(TCONFIG_MIPSR2)
static void asp_discovery(int argc, char **argv)
{
	char *cmd[6];
	const char *p;
	int n, is_number;

	if (argc == 0 || (argc == 1 && strcmp(argv[0], "off") == 0))
		return;

	if (strcmp(argv[0], "arping") != 0 && strcmp(argv[0], "traceroute") != 0 && strcmp(argv[0], "nc") != 0 && strcmp(argv[0], "all") != 0) {
		fprintf(stderr, "Invalid discovery command: %s\n", argv[0]);
		return;
	}

	n = 0;
	cmd[n++] = "/usr/sbin/discovery.sh";
	cmd[n++] = argv[0];

	/* append target (wan/lan/both) */
	if (argc > 1 && (strcmp(argv[1], "lan") == 0 || strcmp(argv[1], "wan") == 0 || strcmp(argv[1], "both") == 0))
		cmd[n++] = argv[1];

	/* append 'clear' flag */
	if (argc > 2 && strcmp(argv[2], "clear") == 0)
		cmd[n++] = argv[2];

	/* append probe limit (numeric) */
	if (argc > 3 && *argv[3]) {
		is_number = 1;
		for (p = argv[3]; *p; ++p) {
			if (!isdigit((unsigned char)*p)) {
				is_number = 0;
				break;
			}
		}
		if (is_number)
			cmd[n++] = argv[3];
	}

	cmd[n] = NULL;
	_eval(cmd, NULL, 0, NULL);
}
#endif

static const char *resmsg_get(void)
{
	return webcgi_safeget("resmsg", "");
}

void resmsg_set(const char *msg)
{
	webcgi_set("resmsg", strdup(msg));
}

int resmsg_fread(const char *fname)
{
	char s[256];
	char *p;

	f_read_string(fname, s, sizeof(s));

	if ((p = strchr(s, '\n')) != NULL)
		*p = 0;

	if (s[0]) {
		resmsg_set(s);
		return 1;
	}

	return 0;
}

static void asp_resmsg(int argc, char **argv)
{
	char *p;

	if ((p = js_string(webcgi_safeget("resmsg", (argc > 0) ? argv[0] : ""))) == NULL)
		return;

	web_printf("\nresmsg='%s';\n", p);
	free(p);
}

static void asp_resreset(int argc, char **argv)
{
	char *p;

	if ((p = js_string(webcgi_safeget("resreset", (argc > 0) ? argv[0] : ""))) == NULL)
		return;

	web_printf("\nresreset='%s';\n", p);
	free(p);
}

static int webcgi_nvram_set(const nvset_t *v, const char *name, int write)
{
	char *p, *e;
	int n;
	long l;
	unsigned u[6];
	int ok;
	int dirty;
#ifdef TCONFIG_IPV6
	struct in6_addr addr;
#endif

	if ((p = webcgi_get((char*)name)) == NULL)
		return 0;

	logmsg(LOG_DEBUG, "*** [tomato] %s: [%s] %s=%s", __FUNCTION__, v->name, (char*)name, p);

	dirty = 0;
	ok = 1;
	switch (v->vtype) {
		case VT_TEXT:
			p = unix_string(p); /* NOTE: p = malloc'd */
			/* drop */
		case VT_LENGTH:
			n = strlen(p);
			if ((n < v->va.i) || (n > v->vb.i))
				ok = 0;
			break;
		case VT_RANGE:
			l = strtol(p, &e, 10);
			if ((p == e) || (*e) || (l < v->va.l) || (l > v->vb.l))
				ok = 0;
			break;
		case VT_IP:
			if (strlen(p) > 0 || v->va.i) {
				char tail;
				if ((sscanf(p, "%3u.%3u.%3u.%3u%c", &u[0], &u[1], &u[2], &u[3], &tail) != 4) ||
				    (u[0] > 255) || (u[1] > 255) || (u[2] > 255) || (u[3] > 255))
					ok = 0;
			}
			break;
		case VT_MAC:
			if ((sscanf(p, "%2x:%2x:%2x:%2x:%2x:%2x", &u[0], &u[1], &u[2], &u[3], &u[4], &u[5]) != 6) ||
			    (u[0] > 255) || (u[1] > 255) || (u[2] > 255) || (u[3] > 255) || (u[4] > 255) || (u[5] > 255))
				ok = 0;
			break;
#ifdef TCONFIG_IPV6
		case VT_IPV6:
			if (strlen(p) > 0 || v->va.i) {
				if (inet_pton(AF_INET6, p, &addr) != 1)
					ok = 0;
			}
			break;
#endif
		default:
			/* shutup gcc */
			break;
	}
	if (!ok) {
		if (v->vtype == VT_TEXT)
			free(p);

		return -1;
	}
	if (write) {
		if (!nvram_match((char *)name, p)) {
			if (v->vtype != VT_TEMP)
				dirty = 1;

			// logmsg(LOG_DEBUG, "*** [tomato] %s: nvram set %s=%s", __FUNCTION__, name, p);
			nvram_set(name, p);
		}
	}
	if (v->vtype == VT_TEXT)
		free(p);

	return dirty;
}

static int nv_wl_find(int idx, int unit, int subunit, void *param)
{
	static const char *const secret_fields[] = {
		"wpa_psk", "passphrase", "key1", "key2", "key3", "key4"
	};
	nv_list_t *p = param;
	const char *security = webcgi_get(wl_nvname("security_mode", unit, subunit));
	int open_network = (security && strcmp(security, "disabled") == 0);
	const char *name;
	int ok, i;

	/*
	 * The security mode is in the same POST as the credentials. For an
	 * open network, ignore even stale posted credentials and clear them
	 * below when processing wl_security_mode. Keep PSK validation intact
	 * for every other security mode.
	 */
	if (open_network) {
		for (i = 0; i < (int)(sizeof(secret_fields) / sizeof(secret_fields[0])); ++i) {
			if (strcmp(p->v->name + 3, secret_fields[i]) == 0)
				return 0;
		}
	}

	name = wl_nvname(p->v->name + 3, unit, subunit);
	ok = webcgi_nvram_set(p->v, name, p->write);
	if (ok < 0)
		return 1;

	if (p->write && open_network && strcmp(p->v->name, "wl_security_mode") == 0) {
		for (i = 0; i < (int)(sizeof(secret_fields) / sizeof(secret_fields[0])); ++i) {
			const char *key = wl_nvname(secret_fields[i], unit, subunit);
			if (*nvram_safe_get(key)) {
				nvram_set(key, "");
				ok = 1;
			}
		}
	}

	p->dirty |= ok;
	return 0;
}

#if defined(TCONFIG_BCMARM) || defined(CONFIG_BCMWL6)
static int nv_wl_bwcap_chanspec(int idx, int unit, int subunit, void *param)
{
	char chan_spec[32];
	char *ch, *nbw_cap, *nctrlsb;
	int write = *((int *)param);
	ch      = webcgi_get(wl_nvname("channel", unit, 0));
	nbw_cap = webcgi_get(wl_nvname("nbw_cap", unit, 0));
	nctrlsb = webcgi_get(wl_nvname("nctrlsb", unit, 0));

	if (!ch && !nbw_cap && !nctrlsb)
		return 0;

	if (ch == NULL || !*ch)
		ch = nvram_get(wl_nvname("channel", unit, 0));

	if (nbw_cap == NULL || !*nbw_cap)
		nbw_cap = nvram_get(wl_nvname("nbw_cap", unit, 0));

	if (nctrlsb == NULL || !*nctrlsb)
		nctrlsb = nvram_get(wl_nvname("nctrlsb", unit, 0));

	if (!ch || !nbw_cap || !nctrlsb || !*ch || !*nbw_cap || !*nctrlsb)
		return 1;

	memset(chan_spec, 0, sizeof(chan_spec));
	strlcpy(chan_spec, ch, sizeof(chan_spec));
	switch (atoi(nbw_cap)) {
		case 0:
			if (write)
				nvram_set(wl_nvname("bw_cap", unit, 0), "1");
			break;
		case 1:
			if (write)
				nvram_set(wl_nvname("bw_cap", unit, 0), "3");
			if (*ch != '0')
				*(chan_spec + strlen(chan_spec)) = *nctrlsb;
			break;
		case 3:
			if (write)
				nvram_set(wl_nvname("bw_cap", unit, 0), "7");
			if (*ch != '0')
				strlcpy(chan_spec + strlen(chan_spec), "/80", sizeof(chan_spec) - strlen(chan_spec)); /* size of the chan_spec array - the currently used */
			break;
	}
	if (write)
		nvram_set(wl_nvname("chanspec", unit, 0), chan_spec);

	return 0;
}
#endif

static int save_variables(int write)
{
	const nvset_t *v;
	char *p;
	int n;
	int ok;
	char s[256], t[256];
	int dirty;
	static const char *msgf = "The field \"%s\" is invalid. Please report this problem.";
	nv_list_t nv;

	dirty = 0;
	nv.write = write;
	for (v = nvset_list; v->name; ++v) {
		ok = webcgi_nvram_set(v, v->name, write);

#if !defined(TOMATO64) || defined(TOMATO64_BCM53XX)
		if ((ok >= 0) && (strncmp(v->name, "wl_", 3) == 0)) {
			nv.dirty = dirty;
			nv.v = v;
			if (foreach_wif(1, &nv, nv_wl_find) == 0)
				ok |= nv.dirty;
			else
				ok = -1;
		}
#endif /* !TOMATO64 || TOMATO64_BCM53XX */

		if (ok < 0) {
			snprintf(s, sizeof(s), msgf, v->name);
			resmsg_set(s);
			return 0;
		}
		dirty |= ok;
	}

	/* special cases */
#if defined(TCONFIG_BCMARM) || defined(CONFIG_BCMWL6)
	foreach_wif(0, &write, nv_wl_bwcap_chanspec);
#endif

	char *p1, *p2;
	if (((p1 = webcgi_get("set_password_1")) != NULL) && (strcmp(p1, "**********") != 0)) {
		if (((p2 = webcgi_get("set_password_2")) != NULL) && (strcmp(p1, p2) == 0)) {
			if ((write) && (!nvram_match("http_passwd", p1))) {
				dirty = 1;
				nvram_set("http_passwd", p1);
			}
		}
		else {
			snprintf(s, sizeof(s), msgf, "password");
			resmsg_set(s);
			return 0;
		}
	}

	for (n = 0; n < 50; ++n) {
		snprintf(s, sizeof(s), "rrule%d", n);
		if ((p = webcgi_get(s)) != NULL) {
			if (strlen(p) > 2048) {
				memset(t, 0, sizeof(t));
				strlcpy(t, s, sizeof(t));
				snprintf(s, sizeof(s), msgf, t);
				resmsg_set(s);
				return 0;
			}
			if ((write) && (!nvram_match(s, p))) {
				dirty = 1;
				// logmsg(LOG_DEBUG, "*** [tomato] %s: nvram set %s=%s", __FUNCTION__, s, p);
				nvram_set(s, p);
			}
		}
	}

	return (write) ? dirty : 1;
}

#ifdef TCONFIG_DNSCRYPT
/* Called after the validation pass. Keep the publication lock through
 * the normal GUI commit, but never wait here for network I/O */
static int save_dnscrypt(int *fd)
{
	char data[DNSCRYPT_DATA_SIZE], old_name[41];
	const char *name;

	if (!webcgi_get("dnscrypt_proxy") && !webcgi_get("dnscrypt_resolver") && !webcgi_get("dnscrypt_manual") && !webcgi_get("dnscrypt_update"))
		return 0;

	/* Save can precede both service startup and the first cron run */
	if (!dnscrypt_cache_ready()) {
		resmsg_set("DNSCrypt cache directory unavailable.");
		return -1;
	}
	*fd = open(DNSCRYPT_LIST_CACHE ".publish", O_CREAT | O_RDWR, 0600);
	if (*fd < 0 || flock(*fd, LOCK_EX | LOCK_NB) < 0) {
		resmsg_set("DNSCrypt update in progress. Please retry.");
		return -1;
	}

	name = webcgi_get("dnscrypt_resolver");
	if (!name || !atoi(webcgi_safeget("dnscrypt_proxy", nvram_safe_get("dnscrypt_proxy"))) || atoi(webcgi_safeget("dnscrypt_manual", nvram_safe_get("dnscrypt_manual"))))
		return 0;

	if (!dnscrypt_snapshot(name, data)) {
		resmsg_set("DNSCrypt resolver unavailable. Reload the page and select a resolver.");
		return -1;
	}
	if (!*data || nvram_match("dnscrypt_resolver_data", data))
		return 0;

	/* Keep the name and endpoint paired even if NVRAM is full */
	strlcpy(old_name, nvram_safe_get("dnscrypt_resolver"), sizeof(old_name));
	if (strcmp(old_name, name)) {
		nvram_set("dnscrypt_resolver", name);
		if (!nvram_match("dnscrypt_resolver", name)) {
			resmsg_set("Could not save DNSCrypt resolver name.");
			return -1;
		}
	}
	nvram_set("dnscrypt_resolver_data", data);
	if (!nvram_match("dnscrypt_resolver_data", data)) {
		nvram_set("dnscrypt_resolver", old_name);
		resmsg_set("Could not save DNSCrypt resolver data.");
		return -1;
	}
	return 1;
}
#endif

static void wo_tomato(char *url)
{
	const char *redir;
	char *v;
	int i, ajax, nvset, commit, force_commit;
#ifdef TCONFIG_DNSCRYPT
	int dns_fd = -1, dns_dirty = 0;
#endif

	nvset = atoi(webcgi_safeget("_nvset", "1"));
	redir = webcgi_safeget("_redirect", "");
	commit = atoi(webcgi_safeget("_commit", "1"));
	force_commit = atoi(webcgi_safeget("_force_commit", "0"));
	ajax = atoi(webcgi_safeget("_ajax", "0"));
	rboot = atoi(webcgi_safeget("_reboot", "0"));
#ifdef TOMATO64_X86_64
	fastrboot = atoi(webcgi_safeget("_fastreboot", "0"));
#endif /* TOMATO64_X86_64 */

	if (!*redir)
		send_header(200, NULL, mime_html, 0);

	if (nvset) {
		if (!save_variables(0)
#ifdef TCONFIG_DNSCRYPT
		    || (dns_dirty = save_dnscrypt(&dns_fd)) < 0
#endif
		) {
#ifdef TCONFIG_DNSCRYPT
			if (dns_fd >= 0)
				close(dns_fd);
#endif
			if (ajax)
				web_printf("@msg:%s", resmsg_get());
			else
				parse_asp("error.asp");

			return;
		}
#ifdef TCONFIG_DNSCRYPT
		commit = (save_variables(1) || dns_dirty) && commit;
#else
		commit = save_variables(1) && commit;
#endif

		resmsg_set("Settings saved.");
	}

#ifdef TOMATO64_X86_64
	if (rboot || fastrboot) {
		if (rboot) {
			parse_asp("reboot.asp");
		} else if (fastrboot) {
			parse_asp("reboot-fast.asp");
		}
	}
#else
	if (rboot)
		parse_asp("reboot.asp");
#endif /* TOMATO64_X86_64 */
	else {
		if (ajax)
			web_printf("@msg:%s", resmsg_get());
		else if (atoi(webcgi_safeget("_moveip", "0")) || atoi(webcgi_safeget("dhcp_moveip", "0")))
			parse_asp("saved-moved.asp");
		else if (!*redir)
			parse_asp("saved.asp");
	}

	if (commit || force_commit) {
		logmsg(LOG_DEBUG, "*** [tomato] %s: commit from tomato.cgi", __FUNCTION__);
		nvram_commit_x();
	}

#ifdef TCONFIG_DNSCRYPT
	if (dns_fd >= 0)
		close(dns_fd);
#endif
	if ((v = webcgi_get("_service")) != NULL && *v != 0) {
		if (!*redir) {
			if (ajax)
				web_printf(" Some services are being restarted...");

			web_close();
		}
		sleep(1);

		if (*v == '*') /* restart everything */
			kill(1, SIGHUP);
		else
			exec_service(v);
	}

	for (i = atoi(webcgi_safeget("_sleep", "0")); i > 0; --i)
		sleep(1);

	if (*redir)
		redirect(redir);

	if (rboot) {
		web_close();
		sleep(1);
		kill(1, SIGTERM);
	}
#ifdef TOMATO64_X86_64
	if (fastrboot) {
		web_close();
		system("fast-reboot");
	}
#endif /* TOMATO64_X86_64 */
}

static void wo_update(char *url)
{
	const aspapi_t *api;
	const char *name;
	int argc;
	char *argv[16];
	char s[32];

	if ((name = webcgi_get("exec")) != NULL) {
		for (api = aspapi; api->name; ++api) {
			if (strcmp(api->name, name) == 0) {
				for (argc = 0; argc < 16; ++argc) {
					snprintf(s, sizeof(s), "arg%d", argc);
					if ((argv[argc] = (char *)webcgi_get(s)) == NULL)
						break;
				}
				api->exec(argc, argv);
				break;
			}
		}
	}
}

static void wo_service(char *url)
{
	int n;

	exec_service(webcgi_safeget("_service", ""));

	if ((n = atoi(webcgi_safeget("_sleep", "2"))) <= 0)
		n = 2;

	sleep(n);

	common_redirect();
}

static void wo_shutdown(char *url)
{
	parse_asp("shutdown.asp");
	web_close();
	sleep(1);

	kill(1, SIGQUIT);
}

static void wo_nvcommit(char *url)
{
	parse_asp("saved.asp");
	web_close();
	nvram_commit();
}

static void wo_updatelast(char *url)
{
	if (strcmp(nvram_safe_get("os_version_last"), tomato_shortver)) {
		nvram_set("os_version_last", tomato_shortver);
		nvram_commit();
	}
}

const struct mime_handler mime_handlers[] = {
/*	  pattern			mime_type				cache  input(path,len,boundary)	output(path)		auth */
#ifdef TOMATO64
	{ "api/v1/**",			mime_json,				0,	wi_generic_noid,	wo_api,			1 },
#ifdef TOMATO64_BE14000
	{ "panel/screen.png",		NULL,					0,	wi_generic_noid,	wo_panel_screen,	1 },
	{ "panel/input.cgi",		NULL,					0,	wi_generic,		wo_panel_input,		1 },
#endif /* TOMATO64_BE14000 */
#ifdef TOMATO64_HAS_MT7996APP
	{ "mt7996app/**",		NULL,					0,	wi_generic_noid,	wo_mt7996app,		1 },
#endif /* TOMATO64_HAS_MT7996APP */
#ifdef TCONFIG_DOCKER
	{ "docker/compose",		NULL,					0,	wi_docker_compose,	wo_docker,		1 },
	{ "docker/stack|docker/ctl|docker/prune", NULL,			0,	wi_generic,		wo_docker_post,		1 },
	{ "docker/**",			NULL,					0,	wi_generic_noid,	wo_docker,		1 },
#endif /* TCONFIG_DOCKER */
#endif /* TOMATO64 */
	{ "update.cgi",			mime_javascript,			0,	wi_generic,		wo_update,		1 },
	{ "tomato.cgi",			NULL,					0,	wi_generic,		wo_tomato,		1 },

	{ "cfe/*.bin",			mime_binary,				0,	wi_generic,		wo_cfe,			1 },
	{ "nvram/*.txt",		mime_binary,				0,	wi_generic,		wo_nvram,		1 },
#ifdef TCONFIG_TINC
	{ "tinc-topology.cgi",		mime_plain,				0,	wi_generic,		wo_tinc_topology,	1 },
#endif
	{ "ipt/*.txt",			mime_binary,				0,	wi_generic,		wo_iptables,		1 },
#ifdef TCONFIG_IPV6
	{ "ip6t/*.txt",			mime_binary,				0,	wi_generic,		wo_ip6tables,		1 },
#endif
	{ "cfg/*.cfg",			NULL,					0,	wi_generic,		wo_backup,		1 },
	{ "restore.cgi",		mime_html,				0,	wi_restore,		wo_restore,		1 },
	{ "defaults.cgi",		mime_html,				0,	wi_generic,		wo_defaults,		1 },

	{ "stats/*.gz",			NULL,					0,	wi_generic,		wo_statsbackup,		1 },
	{ "restorestats.cgi",		NULL,					0,	wi_statsrestore,	wo_statsrestore,	1 },

	{ "logs/view.cgi",		NULL,					0,	wi_generic,		wo_viewlog,		1 },
	{ "logs/*.txt",			NULL,					0,	wi_generic,		wo_syslog,		1 },
	{ "webmon_**",			NULL,					0,	wi_generic,		wo_syslog,		1 },

	{ "logout.asp",			NULL,					0,	wi_generic,		wo_asp,			1 },
	{ "clearcookies.asp",		NULL,					0,	wi_generic,		wo_asp,			1 },

//	{ "spin.gif",			NULL,					0,	wi_generic_noid,	wo_spin,		1 },

	{ "**.asp",			NULL,					0,	wi_generic_noid,	wo_asp,			1 },
	{ "**.css",			"text/css",				12,	wi_generic_noid,	do_file,		1 },
	{ "**.htm|**.html",		mime_html,				2,	wi_generic_noid,	do_file,		1 },
	{ "**.gif",			"image/gif",				12,	wi_generic_noid,	do_file,		1 },
	{ "**.jpg",			"image/jpeg",				12,	wi_generic_noid,	do_file,		1 },
	{ "**.png",			"image/png",				12,	wi_generic_noid,	do_file,		1 },
	{ "**.js",			mime_javascript,			12,	wi_generic_noid,	do_file,		1 },
	{ "**.jsx",			mime_javascript,			0,	wi_generic,		wo_asp,			1 },
	{ "**.svg",			"image/svg+xml",			0,	wi_generic_noid,	wo_asp,			1 },
	{ "**.txt",			mime_plain,				2,	wi_generic_noid,	do_file,		1 },
	{ "**.bin",			mime_binary,				0,	wi_generic_noid,	do_file,		1 },
	{ "**.bino",			mime_octetstream,			0,	wi_generic_noid,	do_file,		1 },
	{ "favicon.ico",		"image/x-icon",				24,	wi_generic_noid,	do_file,		1 },
	{ "**/cgi-bin/**|**.sh",	NULL,					0,	wi_cgi_bin,		wo_cgi_bin,		1 },
	{ "**.tar|**.gz",		mime_binary,				0,	wi_generic_noid,	do_file,		1 },
	{ "shell.cgi",			mime_javascript,			0,	wi_generic,		wo_shell,		1 },
	{ "wpad.dat|proxy.pac",		"application/x-ns-proxy-autoconfig",	0,	wi_generic_noid,	do_file,		0 },

	{ "webmon.cgi",			mime_javascript,			0,	wi_generic,		wo_webmon,		1 },
	{ "dhcpc.cgi",			NULL,					0,	wi_generic,		wo_dhcpc,		1 },
	{ "dhcpd.cgi",			mime_javascript,			0,	wi_generic,		wo_dhcpd,		1 },
	{ "nvcommit.cgi",		NULL,					0,	wi_generic,		wo_nvcommit,		1 },
	{ "updatelast.cgi",		NULL,					0,	wi_generic,		wo_updatelast,		1 },
	{ "ping.cgi",			mime_javascript,			0,	wi_generic,		wo_ping,		1 },
	{ "trace.cgi",			mime_javascript,			0,	wi_generic,		wo_trace,		1 },
	{ "upgrade.cgi",		mime_html,				0,	wi_upgrade,		wo_flash,		1 },
#ifdef TCONFIG_UPNP
	{ "upnp.cgi",			NULL,					0,	wi_generic,		wo_upnp,		1 },
#endif /* TCONFIG_UPNP */
	{ "wakeup.cgi",			NULL,					0,	wi_generic,		wo_wakeup,		1 },
	{ "wlradio.cgi",		NULL,					0,	wi_generic,		wo_wlradio,		1 },
	{ "resolve.cgi",		mime_javascript,			0,	wi_generic,		wo_resolve,		1 },
	{ "expct.cgi",			mime_html,				0,	wi_generic,		wo_expct,		1 },
	{ "service.cgi",		NULL,					0,	wi_generic,		wo_service,		1 },
	{ "shutdown.cgi",		mime_html,				0,	wi_generic,		wo_shutdown,		1 },
#ifdef TCONFIG_OPENVPN
	{ "vpnstatus.cgi",		mime_javascript,			0,	wi_generic,		wo_ovpn_status,		1 },
	{ "vpngenkey.cgi",		mime_javascript,			0,	wi_generic,		wo_ovpn_genkey,		1 },
#ifdef TCONFIG_KEYGEN
	{ "vpn/ClientConfig.tgz",	mime_binary,				0,	wi_generic,		wo_ovpn_genclientconfig,1 },
#endif
#endif
#ifdef TCONFIG_PPTPD
	{ "pptpd.cgi",			mime_javascript,			0,	wi_generic,		wo_pptpdcmd,		1 },
#endif
#ifdef TCONFIG_USB
	{ "usbcmd.cgi",			mime_javascript,			0,	wi_generic,		wo_usbcommand,		1 },
	{ "wwansignal.cgi",		mime_html,				0,	wi_generic,		wo_wwansignal,		1 },
	{ "wwansms.cgi",		mime_html,				0,	wi_generic,		wo_wwansms,		1 },
	{ "wwansmsdelete.cgi",		mime_html,				0,	wi_generic,		wo_wwansms_delete,	1 },
#endif
#ifdef TCONFIG_IPERF
	{ "iperfstatus.cgi",		mime_javascript,			0,	wi_generic,		wo_ttcpstatus,		1 },
	{ "iperfrun.cgi",		mime_javascript,			0,	wi_generic,		wo_ttcprun,		1 },
	{ "iperfkill.cgi",		mime_javascript,			0,	wi_generic,		wo_ttcpkill,		1 },
#endif
#ifdef BLACKHOLE
	{ "blackhole.cgi",		NULL,					0,	wi_blackhole,		NULL,			1 },
#endif
#ifdef TCONFIG_NOCAT
	{ "uploadsplash.cgi",		NULL,					0,	wi_uploadsplash,	wo_uploadsplash,	1 },
	{ "ext/uploadsplash.cgi",	NULL,					0,	wi_uploadsplash,	wo_uploadsplash,	1 },
#endif
	{ NULL,				NULL,					0,	NULL,			NULL,			1 }
};
