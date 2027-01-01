#include <tomato_config.h>

/*
 *
 * Tomato Firmware
 * Copyright (C) 2006-2009 Jonathan Zarate
 *
 * Fixes/updates (C) 2018 - 2026 pedro
 * https://freshtomato.org/
 *
 */

/*
 *
 * WARNING
 * Duplicate entries will cause segfaults.
 * Use ifdefs to ensure only one entry exists.
 *
 */


#include "tomato_profile.h"
#include <string.h>
#include <shutils.h>
#ifdef TCONFIG_BCMARM
 #include <stdio.h>
 #include <ctype.h>
 #include <wlioctl.h>
 #include <bcmnvram.h>
#else
 #include <ctype.h>
 #include <bcmnvram.h>
#endif
#include <shared.h>
#include "defaults.h"
#if MWAN_MAX < 1 || MWAN_MAX > 8
 #error "Unsupported MWAN_MAX range"
#endif
#if BRIDGE_COUNT < 1 || BRIDGE_COUNT > 16
 #error "Unsupported BRIDGE_COUNT range"
#endif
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

/*
 * Use Broadcom's nvram_tuple for all default tables. The common two-field
 * initializers set name and value; next is zero-initialized by C.
 */

struct nvram_tuple rstats_defaults[] = {
	{ "rstats_path",		""				},
	{ "rstats_stime",		"48"				},
	{ "rstats_offset",		"1"				},
	{ "rstats_data",		""				},
	{ "rstats_exclude",		""				},
	{ "rstats_sshut",		"1"				},
	{ "rstats_bak",			"0"				},
	{ NULL, NULL }
};

struct nvram_tuple cstats_defaults[] = {
	{ "cstats_path",		""				},
	{ "cstats_stime",		"48"				},
	{ "cstats_offset",		"1"				},
	{ "cstats_labels",		"0"				},
	{ "cstats_exclude",		""				},
	{ "cstats_include",		""				},
	{ "cstats_all",			"1"				},
	{ "cstats_sshut",		"1"				},
	{ "cstats_bak",			"0"				},
	{ NULL, NULL }
};

#ifdef TCONFIG_FTP
struct nvram_tuple ftp_defaults[] = {
	{ "ftp_super",			"0"				},
	{ "ftp_anonymous",		"0"				},
	{ "ftp_dirlist",		"0"				},
	{ "ftp_port",			"21"				},
	{ "ftp_max",			"0"				},
	{ "ftp_ipmax",			"0"				},
	{ "ftp_staytimeout",		"300"				},
	{ "ftp_rate",			"0"				},
	{ "ftp_anonrate",		"0"				},
	{ "ftp_anonroot",		""				},
	{ "ftp_pubroot",		""				},
	{ "ftp_pvtroot",		""				},
	{ "ftp_users",			""				},
	{ "ftp_custom",			""				},
	{ "ftp_sip",			""				},	/* wan ftp access: source ip address(es) */
	{ "ftp_limit",			"0,3,60"			},
	{ "ftp_tls",			"0"				},
	{ "log_ftp",			"0"				},
	{ NULL, NULL }
};
#endif /* TCONFIG_FTP */

#ifdef TCONFIG_SNMP
struct nvram_tuple snmp_defaults[] = {
	{ "snmp_port",			"161"				},
	{ "snmp_remote",		"0"				},
	{ "snmp_remote_sip",		""				},
	{ "snmp_location",		""				},
	{ "snmp_contact",		""				},
	{ "snmp_ro",			""				},
	{ "snmp_name",			""				},
	{ "snmp_descr",			""				},
	{ NULL, NULL }
};
#endif /* TCONFIG_SNMP */

#ifdef TCONFIG_UPNP
#define BRIDGE_BLOCK_UPNP(i) \
	{ "upnp_lan" #i,		""				},

struct nvram_tuple upnp_defaults[] = {
	{ "upnp_secure",		"1"				},
	{ "upnp_port",			"0"				},
	{ "upnp_ssdp_interval",		"900"				},	/* SSDP interval */
	{ "upnp_custom",		""				},
	{ "upnp_lan",			""				},
#if BRIDGE_COUNT >= 2
 BRIDGE_BLOCK_UPNP(1)
#endif
#if BRIDGE_COUNT >= 3
 BRIDGE_BLOCK_UPNP(2)
#endif
#if BRIDGE_COUNT >= 4
 BRIDGE_BLOCK_UPNP(3)
#endif
#if BRIDGE_COUNT >= 5
 BRIDGE_BLOCK_UPNP(4)
#endif
#if BRIDGE_COUNT >= 6
 BRIDGE_BLOCK_UPNP(5)
#endif
#if BRIDGE_COUNT >= 7
 BRIDGE_BLOCK_UPNP(6)
#endif
#if BRIDGE_COUNT >= 8
 BRIDGE_BLOCK_UPNP(7)
#endif
#if BRIDGE_COUNT >= 9
 BRIDGE_BLOCK_UPNP(8)
#endif
#if BRIDGE_COUNT >= 10
 BRIDGE_BLOCK_UPNP(9)
#endif
#if BRIDGE_COUNT >= 11
 BRIDGE_BLOCK_UPNP(10)
#endif
#if BRIDGE_COUNT >= 12
 BRIDGE_BLOCK_UPNP(11)
#endif
#if BRIDGE_COUNT >= 13
 BRIDGE_BLOCK_UPNP(12)
#endif
#if BRIDGE_COUNT >= 14
 BRIDGE_BLOCK_UPNP(13)
#endif
#if BRIDGE_COUNT >= 15
 BRIDGE_BLOCK_UPNP(14)
#endif
#if BRIDGE_COUNT >= 16
 BRIDGE_BLOCK_UPNP(15)
#endif
#if 0	/* disabled for miniupnpd */
	{ "upnp_max_age",		"180"				},	/* Max age */
	{ "upnp_config",		"0"				},
#endif
	{ NULL, NULL }
};
#endif /* TCONFIG_UPNP */

#ifdef TCONFIG_BCMBSD
struct nvram_tuple bsd_defaults[] = {
	{ "bsd_role", 		 	"3"				},	/* Band Steer Daemon; 0:Disable, 1:Primary, 2:Helper, 3:Standalone */
	{ "bsd_hport", 		 	"9877"				},	/* BSD helper port */
	{ "bsd_pport", 		 	"9878"				},	/* BSD Primary port */
	{ "bsd_helper", 		"192.168.1.232"			},	/* BSD primary ipaddr */
	{ "bsd_primary", 		"192.168.1.231"			},	/* BSD Helper ipaddr */
#if 0
	{ "bsd_msglevel", 		"0x000010"			},	/* BSD_DEBUG_STEER */
	{ "bsd_dbg", 		 	"1"				},
#endif
#ifdef TCONFIG_AC3200 /* Tri-Band */
#ifdef TCONFIG_AC5300 /* Tri-Band */
	{"bsd_ifnames",			"eth1 eth2 eth3"		},
#else
	{"bsd_ifnames",			"eth2 eth1 eth3"		},
#endif
	{"wl0_bsd_steering_policy",	"0 5 3 -52 0 110 0x22"		},
	{"wl1_bsd_steering_policy",	"80 5 3 -82 0 0 0x20"		},
	{"wl2_bsd_steering_policy",	"0 5 3 -82 0 0 0x28"		},
	{"wl0_bsd_sta_select_policy",	"10 -52 0 110 0 1 1 0 0 0 0x122"},
	{"wl1_bsd_sta_select_policy",	"10 -82 0 0 0 1 1 0 0 0 0x24"	},
	{"wl2_bsd_sta_select_policy",	"10 -82 0 0 0 1 1 0 0 0 0x28"	},
#ifdef TCONFIG_AC5300 /* Tri-Band */
	{"wl0_bsd_if_select_policy",	"eth3 eth2"			},
	{"wl1_bsd_if_select_policy",	"eth1 eth3"			},
	{"wl2_bsd_if_select_policy",	"eth1 eth2"			},
#else
	{"wl0_bsd_if_select_policy",	"eth3 eth1"			},
	{"wl1_bsd_if_select_policy",	"eth2 eth3"			},
	{"wl2_bsd_if_select_policy",	"eth2 eth1"			},
#endif
	{"wl0_bsd_if_qualify_policy",	"0 0x0"				},	/* bandwidth utilization disabled ; all clients possible (0x0) */
	{"wl1_bsd_if_qualify_policy",	"60 0x0"			},	/* bandwidth utilization is less than 60 % ; all clients possible (0x0) */
	{"wl2_bsd_if_qualify_policy",	"0 0x4"				},	/* bandwidth utilization disabled ; only AC clients possible (0x04) */
	{"bsd_bounce_detect",		"180 2 3600"			},
	{"bsd_aclist_timeout",		"3"				},
#else /* Dual-Band */
#ifndef TOMATO64
	{"bsd_ifnames",			"eth1 eth2"			},
#else
	{"bsd_ifnames",			"wl0 wl1"			},
#endif /* TOMATO64 */
	{"wl0_bsd_steering_policy",	"0 5 3 -52 0 110 0x22"		},	/* Steering Trigger Condition 2,4 GHz: RSSI greater than -52 OR PHYRATE (HIGH) greater than or equal to 110 Mbit/s */
	{"wl1_bsd_steering_policy",	"80 5 3 -82 0 0 0x20"		},	/* Steering Trigger Condition 5 GHz: RSSI less than or equal to -82 OR bandwidth use exceeds 80 % */
	{"wl0_bsd_sta_select_policy",	"10 -52 0 110 0 1 1 0 0 0 0x122"},
	{"wl1_bsd_sta_select_policy",	"10 -82 0 0 0 1 1 0 0 0 0x20"	},
#ifndef TOMATO64
	{"wl0_bsd_if_select_policy",	"eth2"				},
	{"wl1_bsd_if_select_policy",	"eth1"				},
#else
	{"wl0_bsd_if_select_policy",	"wl1"				},
	{"wl1_bsd_if_select_policy",	"wl0"				},
#endif /* TOMATO64 */
	{"wl0_bsd_if_qualify_policy",	"0 0x0"				},	/* bandwidth utilization disabled ; all clients possible (0x0) */
	{"wl1_bsd_if_qualify_policy",	"60 0x0"			},	/* bandwidth utilization is less than 60 % ; all clients possible (0x0) */
	{"bsd_bounce_detect",		"180 2 3600"			},
	{"bsd_aclist_timeout",		"3"				},
#endif /* TCONFIG_AC3200 */
	{"bsd_scheme",			"2"				},
	{ NULL, NULL }
};
#endif /* TCONFIG_BCMBSD */

#define WAN_BLOCK_CORE(i) \
	/* always: */ \
	{ "wan" #i "_proto",		"disabled"			}, /* disabled, dhcp, static, pppoe, pptp, l2tp */ \
	{ "wan" #i "_weight",		"1"				}, \
	{ "wan" #i "_ipaddr",		"0.0.0.0"			}, \
	{ "wan" #i "_netmask",		"0.0.0.0"			}, \
	{ "wan" #i "_gateway",		"0.0.0.0"			}, \
	{ "wan" #i "_hwname",		""				}, /* WAN driver name (e.g. et1) */ \
	{ "wan" #i "_hwaddr",		""				}, /* WAN interface MAC address */ \
	{ "wan" #i "_iface",		""				}, \
	{ "wan" #i "_ifname",		""				}, \
	{ "wan" #i "_l2tp_server_ip",	""				}, \
	{ "wan" #i "_pptp_server_ip",	""				}, \
	{ "wan" #i "_pptp_dhcp",	"0"				}, \
	{ "wan" #i "_ppp_username",	""				}, \
	{ "wan" #i "_ppp_passwd",	""				}, \
	{ "wan" #i "_ppp_service",	""				}, \
	{ "wan" #i "_ppp_demand",	"0"				}, \
	{ "wan" #i "_ppp_demand_dnsip",	"198.51.100.1"			}, \
	{ "wan" #i "_ppp_custom",	""				}, \
	{ "wan" #i "_ppp_idletime",	"5"				}, \
	{ "wan" #i "_ppp_redialperiod",	"20"				}, \
	{ "wan" #i "_mtu_enable",	"0"				}, \
	{ "wan" #i "_mtu",		"1500"				}, \
	{ "wan" #i "_modem_ipaddr",	"0.0.0.0"			}, \
	{ "wan" #i "_pppoe_lei",	"10"				}, \
	{ "wan" #i "_pppoe_lef",	"5"				}, \
	{ "wan" #i "_dns",		""				}, /* ip ip ip */ \
	{ "wan" #i "_dns_auto",		"1"				}, \
	{ "wan" #i "_addget",		"0"				}, \
	{ "wan" #i "_ckmtd",		"2"				}, /* check method: 1 - ping, 2 - traceroute, 3 - curl */ \
	{ "wan" #i "_ck_pause",		"0"				}, /* skip mwwatchdog check for this wan */ \
	{ "wan" #i "_mac",		""				}, \
	{ "wan" #i "_qos_obw",		"700"				}, \
	{ "wan" #i "_qos_ibw",		"16000"				}, \
	{ "wan" #i "_qos_overhead",	"0"				}, \
/* #ifdef TOMATO64 */ \
	{ "wan" #i "_ifnameX_vlan",	""				}, \
/* #endif TOMATO64 */ \
	{ "wan" #i "_ifnameX",		NULL				},
#ifdef TCONFIG_BCMARM
 #define WAN_BLOCK_BCMARM(i) \
	{ "wan" #i "_qos_encap",	"0"				},
#else
 #define WAN_BLOCK_BCMARM(i)
#endif
#ifdef TCONFIG_USB
 #define WAN_BLOCK_USB(i) \
	{ "wan" #i "_modem_pin",	""				}, \
	{ "wan" #i "_modem_dev",	""				}, /* /dev/ttyUSB0, /dev/cdc-wdm1... */ \
	{ "wan" #i "_modem_init",	"*99#"				}, \
	{ "wan" #i "_modem_apn",	"internet"			}, \
	{ "wan" #i "_modem_speed",	"00"				}, \
	{ "wan" #i "_modem_band",	"7FFFFFFFFFFFFFFF"		}, /* all - 7FFFFFFFFFFFFFFF, 800MHz - 80000, 1800MHz - 4, 2100MHz - 1, 2600MHz - 40 */ \
	{ "wan" #i "_modem_roam",	"2"				}, /* 0 not supported, 1 supported, 2 no change, 3 roam only */ \
	{ "wan" #i "_modem_type",	""				}, /* hilink, non-hilink, hw-ether, qmi_wwan */ \
	{ "wan" #i "_hilink_ip",	"0.0.0.0"			}, \
	{ "wan" #i "_status_script",	"0"				},
#else
 #define WAN_BLOCK_USB(i)
#endif
#ifdef TCONFIG_ZEBRA
 #define WAN_BLOCK_ZEBRA(i) \
	/* warning! (asp) */ \
	{ "dr_wan" #i "_tx",		"0"				}, \
	{ "dr_wan" #i "_rx",		"0"				},
#else
 #define WAN_BLOCK_ZEBRA(i)
#endif
#ifndef TCONFIG_OPTIMIZE_SIZE_MORE
 #define WAN_BLOCK_EXTRA(i) \
	{ "wan" #i "_ppp_mlppp",	"0"				},
#else
 #define WAN_BLOCK_EXTRA(i)
#endif

#define WAN_BLOCK(i) \
	WAN_BLOCK_CORE(i) \
	WAN_BLOCK_BCMARM(i) \
	WAN_BLOCK_USB(i) \
	WAN_BLOCK_ZEBRA(i) \
	WAN_BLOCK_EXTRA(i)

#define BRIDGE_BLOCK_CORE(i) \
	{ "lan" #i "_ipaddr",		""				}, \
	{ "lan" #i "_netmask",		""				}, \
	{ "lan" #i "_stp",		"0"				}, \
/* #ifdef TOMATO64 */ \
	{ "lan" #i "_ifnames_vlan",	""				}, \
/* #endif TOMATO64 */ \
	{ "dhcpd" #i "_startip",	"" 				}, \
	{ "dhcpd" #i "_endip",		"" 				}, \
	{ "dhcpd" #i "_ostatic",	"0"				}, /* ignore DHCP requests from unknown devices on LANX */ \
	{ "dhcp" #i "_lease",		"1440"				}, \
	{ "bwl_lan" #i "_enable",	"0"				}, \
	{ "bwl_lan" #i "_dlc",		""				}, \
	{ "bwl_lan" #i "_ulc",		""				}, \
	{ "bwl_lan" #i "_dlr",		""				}, \
	{ "bwl_lan" #i "_ulr",		""				}, \
	{ "bwl_lan" #i "_prio",		"2"				},
#ifdef TCONFIG_PROXY
 #define BRIDGE_BLOCK_PROXY(i) \
	{ "multicast_lan" #i,		"0"				}, /* on LANX (brX) */ \
	{ "udpxy_lan" #i,		"0"				}, /* listen on LANX (brX) */
#else
 #define BRIDGE_BLOCK_PROXY(i)
#endif
#ifdef TCONFIG_ZEBRA
 #define BRIDGE_BLOCK_ZEBRA(i) \
	{ "dr_lan" #i "_tx",		"0"				}, /* Dynamic-Routing LAN out */ \
	{ "dr_lan" #i "_rx",		"0"				}, /* Dynamic-Routing LAN in */
#else
 #define BRIDGE_BLOCK_ZEBRA(i)
#endif
#ifdef TCONFIG_USB_EXTRAS
 #define BRIDGE_BLOCK_USB_EXTRAS(i) \
	{ "dnsmasq_pxelan" #i,		"0"				},
#else
 #define BRIDGE_BLOCK_USB_EXTRAS(i)
#endif

#define BRIDGE_BLOCK(i) \
	BRIDGE_BLOCK_CORE(i) \
	BRIDGE_BLOCK_PROXY(i) \
	BRIDGE_BLOCK_ZEBRA(i) \
	BRIDGE_BLOCK_USB_EXTRAS(i)

#ifdef TOMATO64
/* Default WiFi mode per device (WiFi 7 hardware defaults to "be", others to "ax") */
#if defined(TOMATO64_MT3600BE) || defined(TOMATO64_BE12PRO) || defined(TOMATO64_BE14000)
#define WIFI_DEFAULT_MODE	"be"
#else
#define WIFI_DEFAULT_MODE	"ax"
#endif

/* WiFi per-PHY defaults (parameterized for band/mode/channel/width differences) */
#define WIFI_DEF_PHY_BLOCK(p, band, mode, channel, width) \
	{"wifi_phy" #p "_band",		band			}, \
	{"wifi_phy" #p "_mode",		mode			}, \
	{"wifi_phy" #p "_channel",	channel			}, \
	{"wifi_phy" #p "_width",	width			}, \
	{"wifi_phy" #p "_brates",	""			}, \
	{"wifi_phy" #p "_cell_density",	"0"			}, \
	{"wifi_phy" #p "_noscan",	""			}, \
	{"wifi_phy" #p "_power",	""			}, \
	{"wifi_phy" #p "_country",	""			}, \
	{"wifi_phy" #p "_ifaces",	"1"			}, \
	{"wifi_phy" #p "_custom",	""			},

/* WiFi per-interface defaults (generic: disabled, no SSID, no encryption) */
#define WIFI_DEF_IFACE_BLOCK(p, i) \
	{"wifi_phy" #p "iface" #i "_enable",		"0"		}, \
	{"wifi_phy" #p "iface" #i "_mode",		"ap"		}, \
	{"wifi_phy" #p "iface" #i "_essid",		""		}, \
	{"wifi_phy" #p "iface" #i "_bssid",		""		}, \
	{"wifi_phy" #p "iface" #i "_network",		"br0"		}, \
	{"wifi_phy" #p "iface" #i "_hidden",		""		}, \
	{"wifi_phy" #p "iface" #i "_wmm",		"1"		}, \
	{"wifi_phy" #p "iface" #i "_uapsd",		"1"		}, \
	{"wifi_phy" #p "iface" #i "_encryption",	"none"		}, \
	{"wifi_phy" #p "iface" #i "_cipher",		"auto"		}, \
	{"wifi_phy" #p "iface" #i "_key",		""		}, \
	{"wifi_phy" #p "iface" #i "_isolate",		""		}, \
	{"wifi_phy" #p "iface" #i "_br_isolate",	""		}, \
	{"wifi_phy" #p "iface" #i "_ifname",		""		}, \
	{"wifi_phy" #p "iface" #i "_macfilter",		""		}, \
	{"wifi_phy" #p "iface" #i "_maclist",		""		}, \
	{"wifi_phy" #p "iface" #i "_custom",		""		}, \
	{"wifi_phy" #p "iface" #i "_mesh_fwding",	"1"		}, \
	{"wifi_phy" #p "iface" #i "_mesh_rssi_threshold", "0"	}, \
	{"wifi_phy" #p "iface" #i "_ieee80211r",		"0"	}, \
	{"wifi_phy" #p "iface" #i "_nasid",			""	}, \
	{"wifi_phy" #p "iface" #i "_mobility_domain",		""	}, \
	{"wifi_phy" #p "iface" #i "_reassociation_deadline",	""	}, \
	{"wifi_phy" #p "iface" #i "_ft_over_ds",		"0"	}, \
	{"wifi_phy" #p "iface" #i "_ft_psk_generate_local",	"1"	}, \
	{"wifi_phy" #p "iface" #i "_r0_key_lifetime",		""	}, \
	{"wifi_phy" #p "iface" #i "_r1_key_holder",		""	}, \
	{"wifi_phy" #p "iface" #i "_pmk_r1_push",		"0"	}, \
	{"wifi_phy" #p "iface" #i "_r0kh",			""	}, \
	{"wifi_phy" #p "iface" #i "_r1kh",			""	}, \
	{"wifi_phy" #p "iface" #i "_ieee80211k",		"0"	}, \
	{"wifi_phy" #p "iface" #i "_rrm_neighbor_report",	"1"	}, \
	{"wifi_phy" #p "iface" #i "_rrm_beacon_report",		"1"	}, \
	{"wifi_phy" #p "iface" #i "_time_advertisement",	"0"	}, \
	{"wifi_phy" #p "iface" #i "_time_zone",			""	}, \
	{"wifi_phy" #p "iface" #i "_wnm_sleep_mode",		"0"	}, \
	{"wifi_phy" #p "iface" #i "_wnm_sleep_mode_no_keys",	"0"	}, \
	{"wifi_phy" #p "iface" #i "_bss_transition",		"0"	}, \
	{"wifi_phy" #p "iface" #i "_proxy_arp",			"0"	}, \
	{"wifi_phy" #p "iface" #i "_mlo",			"0"	}, \
	{"wifi_phy" #p "iface" #i "_mlo_links",			""	},

/* All 16 ifaces for a given phy (all generic/disabled) */
#define WIFI_DEF_PHY_IFACES(p) \
	WIFI_DEF_IFACE_BLOCK(p, 0) \
	WIFI_DEF_IFACE_BLOCK(p, 1) \
	WIFI_DEF_IFACE_BLOCK(p, 2) \
	WIFI_DEF_IFACE_BLOCK(p, 3) \
	WIFI_DEF_IFACE_BLOCK(p, 4) \
	WIFI_DEF_IFACE_BLOCK(p, 5) \
	WIFI_DEF_IFACE_BLOCK(p, 6) \
	WIFI_DEF_IFACE_BLOCK(p, 7) \
	WIFI_DEF_IFACE_BLOCK(p, 8) \
	WIFI_DEF_IFACE_BLOCK(p, 9) \
	WIFI_DEF_IFACE_BLOCK(p, 10) \
	WIFI_DEF_IFACE_BLOCK(p, 11) \
	WIFI_DEF_IFACE_BLOCK(p, 12) \
	WIFI_DEF_IFACE_BLOCK(p, 13) \
	WIFI_DEF_IFACE_BLOCK(p, 14) \
	WIFI_DEF_IFACE_BLOCK(p, 15)

/* Ifaces 1-15 for phy0 (iface0 is defined explicitly with special defaults) */
#define WIFI_DEF_PHY0_IFACES_1_15 \
	WIFI_DEF_IFACE_BLOCK(0, 1) \
	WIFI_DEF_IFACE_BLOCK(0, 2) \
	WIFI_DEF_IFACE_BLOCK(0, 3) \
	WIFI_DEF_IFACE_BLOCK(0, 4) \
	WIFI_DEF_IFACE_BLOCK(0, 5) \
	WIFI_DEF_IFACE_BLOCK(0, 6) \
	WIFI_DEF_IFACE_BLOCK(0, 7) \
	WIFI_DEF_IFACE_BLOCK(0, 8) \
	WIFI_DEF_IFACE_BLOCK(0, 9) \
	WIFI_DEF_IFACE_BLOCK(0, 10) \
	WIFI_DEF_IFACE_BLOCK(0, 11) \
	WIFI_DEF_IFACE_BLOCK(0, 12) \
	WIFI_DEF_IFACE_BLOCK(0, 13) \
	WIFI_DEF_IFACE_BLOCK(0, 14) \
	WIFI_DEF_IFACE_BLOCK(0, 15)
#endif /* TOMATO64 */

#ifdef TCONFIG_OPENVPN
 #define OVPNS_OCTET_1  "6"
 #define OVPNS_OCTET_2  "7"
 #define OVPNS_OCTET_3  "8"
 #define OVPNS_OCTET_4  "9"
 #define OVPNS_OCTET_5  "10"
 #define OVPNS_OCTET_6  "11"
 #define OVPNS_LOCAL_EXPAND(i) OVPNS_OCTET_##i
 #define OVPNS_LOCAL_OCTET(i)  OVPNS_LOCAL_EXPAND(i)

 #define OVPNP_OCTET_1  "1194"
 #define OVPNP_OCTET_2  "1195"
 #define OVPNP_OCTET_3  "1196"
 #define OVPNP_OCTET_4  "1197"
 #define OVPNP_OCTET_5  "1198"
 #define OVPNP_OCTET_6  "1199"
 #define OVPNP_LOCAL_EXPAND(i) OVPNP_OCTET_##i
 #define OVPNP_LOCAL_OCTET(i)  OVPNP_LOCAL_EXPAND(i)

 #define OVPNS_BLOCK_CORE(i) \
	{ "vpns" #i "_poll",		"0"				}, \
	{ "vpns" #i "_if",		"tun"				}, \
	{ "vpns" #i "_proto",		"udp"				}, \
	{ "vpns" #i "_port",		OVPNP_LOCAL_OCTET(i)		}, \
	{ "vpns" #i "_firewall",	"auto"				}, \
	{ "vpns" #i "_cipher",		"AES-128-CBC"			}, \
	{ "vpns" #i "_digest",		"default"			}, \
	{ "vpns" #i "_dhcp",		"1"				}, \
	{ "vpns" #i "_r1",		"192.168.1.50"			}, \
	{ "vpns" #i "_r2",		"192.168.1.55"			}, \
	{ "vpns" #i "_sn",		"10." OVPNS_LOCAL_OCTET(i) ".0.0"}, \
	{ "vpns" #i "_nm",		"255.255.255.0"			}, \
	{ "vpns" #i "_local",		"10." OVPNS_LOCAL_OCTET(i) ".0.1"}, \
	{ "vpns" #i "_remote",		"10." OVPNS_LOCAL_OCTET(i) ".0.2"}, \
	{ "vpns" #i "_reneg",		"-1"				}, \
	{ "vpns" #i "_hmac",		"-1"				}, \
	{ "vpns" #i "_plan",		""				}, \
	{ "vpns" #i "_pdns",		"0"				}, \
	{ "vpns" #i "_ccd",		"0"				}, \
	{ "vpns" #i "_c2c",		"0"				}, \
	{ "vpns" #i "_ccd_excl",	"0"				}, \
	{ "vpns" #i "_ccd_val",		""				}, \
	{ "vpns" #i "_rgw",		"0"				}, \
	{ "vpns" #i "_userpass",	"0"				}, \
	{ "vpns" #i "_nocert",		"0"				}, \
	{ "vpns" #i "_custom",		""				}, \
	{ "vpns" #i "_static",		""				}, \
	{ "vpns" #i "_ca",		""				}, \
	{ "vpns" #i "_ca_key",		""				}, \
	{ "vpns" #i "_crt",		""				}, \
	{ "vpns" #i "_crl",		""				}, \
	{ "vpns" #i "_key",		""				}, \
	{ "vpns" #i "_dh",		""				}, \
	{ "vpns" #i "_br",		"br0"				}, \
/* #ifdef TOMATO64 */ \
	{ "vpns" #i "_dco",		"0"				}, \
/* #endif TOMATO64 */ \
	{ "vpns" #i "_ecdh",		"0"				},
 #ifdef TCONFIG_OPTIMIZE_SIZE_MORE
  #define OVPNS_BLOCK_CIPH(i) \
	{ "vpns" #i "_crypt",		"secret"			}, \
	{ "vpns" #i "_ncp_ciphers",	"AES-128-GCM:AES-256-GCM:AES-128-CBC:AES-256-CBC"},
 #else
  #define OVPNS_BLOCK_CIPH(i) \
	{ "vpns" #i "_crypt",		"tls"				}, \
	{ "vpns" #i "_ncp_ciphers",	"CHACHA20-POLY1305:AES-128-GCM:AES-256-GCM:AES-128-CBC:AES-256-CBC"},
 #endif
 #define OVPNS_BLOCK(i) \
	OVPNS_BLOCK_CORE(i) \
	OVPNS_BLOCK_CIPH(i)

 #define OVPNC_OCTET_1  "12"
 #define OVPNC_OCTET_2  "13"
 #define OVPNC_OCTET_3  "14"
 #define OVPNC_OCTET_4  "15"
 #define OVPNC_OCTET_5  "16"
 #define OVPNC_OCTET_6  "17"
 #define OVPNC_OCTET_7  "18"
 #define OVPNC_OCTET_8  "19"
 #define OVPNC_OCTET_9  "20"
 #define OVPNC_OCTET_10  "21"
 #define OVPNC_LOCAL_EXPAND(i) OVPNC_OCTET_##i
 #define OVPNC_LOCAL_OCTET(i)  OVPNC_LOCAL_EXPAND(i)

 #define OVPNC_BLOCK_CORE(i) \
	{ "vpnc" #i "_poll",		"0"				}, \
	{ "vpnc" #i "_tchk",		"0"				},	/* check if tunnel is up */ \
	{ "vpnc" #i "_tunchk",		""				},	/* IP to check the tunnel */ \
	{ "vpnc" #i "_if",		"tun"				}, \
	{ "vpnc" #i "_bridge",		"1"				}, \
	{ "vpnc" #i "_nat",		"1"				}, \
	{ "vpnc" #i "_proto",		"udp"				}, \
	{ "vpnc" #i "_addr",		""				}, \
	{ "vpnc" #i "_port",		"1194"				}, \
	{ "vpnc" #i "_retry",		"30"				}, \
	{ "vpnc" #i "_rg",		"0"				}, \
	{ "vpnc" #i "_firewall",	"auto"				}, \
	{ "vpnc" #i "_crypt",		"tls"				}, \
	{ "vpnc" #i "_cipher",		"default"			}, \
	{ "vpnc" #i "_digest",		"default"			}, \
	{ "vpnc" #i "_local",		"10." OVPNC_LOCAL_OCTET(i) ".0.2"}, \
	{ "vpnc" #i "_remote",		"10." OVPNC_LOCAL_OCTET(i) ".0.1"}, \
	{ "vpnc" #i "_nm",		"255.255.255.0"			}, \
	{ "vpnc" #i "_reneg",		"-1"				}, \
	{ "vpnc" #i "_hmac",		"-1"				}, \
	{ "vpnc" #i "_adns",		"0"				}, \
	{ "vpnc" #i "_rgw", 		"0"				}, \
	{ "vpnc" #i "_gw",		""				}, \
	{ "vpnc" #i "_custom",		""				}, \
	{ "vpnc" #i "_static",		""				}, \
	{ "vpnc" #i "_ca",		""				}, \
	{ "vpnc" #i "_crt",		""				}, \
	{ "vpnc" #i "_key",		""				}, \
	{ "vpnc" #i "_br",		"br0"				}, \
	{ "vpnc" #i "_nobind",		"1"				}, \
	{ "vpnc" #i "_routing_val",	""				}, \
	{ "vpnc" #i "_fw",		"1"				}, \
	{ "vpnc" #i "_tlsvername",	"0"				}, \
/* #ifdef TOMATO64 */ \
	{ "vpnc" #i "_dco",		"0"				}, \
/* #endif TOMATO64 */ \
	{ "vpnc" #i "_prio",		""				},
 #ifdef TCONFIG_OPTIMIZE_SIZE_MORE
  #define OVPNC_BLOCK_CIPH(i) \
	{ "vpnc" #i "_ncp_ciphers",	"AES-128-GCM:AES-256-GCM:AES-128-CBC:AES-256-CBC"},
 #else
  #define OVPNC_BLOCK_CIPH(i) \
	{ "vpnc" #i "_ncp_ciphers",	"CHACHA20-POLY1305:AES-128-GCM:AES-256-GCM:AES-128-CBC:AES-256-CBC"},
 #endif

 #define OVPNC_BLOCK(i) \
	OVPNC_BLOCK_CORE(i) \
	OVPNC_BLOCK_CIPH(i)
#endif /* TCONFIG_OPENVPN */

#ifdef TCONFIG_WIREGUARD
 #define WG_OCTET_0  "22"
 #define WG_OCTET_1  "23"
 #define WG_OCTET_2  "24"
 #define WG_OCTET_3  "25"
 #define WG_OCTET_4  "26"
 #define WG_OCTET_5  "27"
 #define WG_OCTET_6  "28"
 #define WG_OCTET_7  "29"
 #define WG_LOCAL_EXPAND(i) WG_OCTET_##i
 #define WG_LOCAL_OCTET(i)  WG_LOCAL_EXPAND(i)

 #define WG_BLOCK(i) \
	{"wg" #i "_enable",		"0"				}, \
	{"wg" #i "_poll",		"0"				}, \
	{"wg" #i "_tchk",		"0"				},	/* check if tunnel is up */ \
	{"wg" #i "_tunchk",		""				},	/* IP to check the tunnel */ \
	{"wg" #i "_sleep",		"1"				},	/* delay at startup */ \
	{"wg" #i "_file",		""				}, \
	{"wg" #i "_key",		""				}, \
	{"wg" #i "_endpoint",		""				}, \
	{"wg" #i "_port",		""				}, \
	{"wg" #i "_ip",			"10." WG_LOCAL_OCTET(i) ".0.1/24"}, \
	{"wg" #i "_fwmark",		"0"				}, \
	{"wg" #i "_mtu",		"1420"				}, \
	{"wg" #i "_preup",		""				}, \
	{"wg" #i "_postup",		""				}, \
	{"wg" #i "_predown",		""				}, \
	{"wg" #i "_postdown",		""				}, \
	{"wg" #i "_aip",		""				}, \
	{"wg" #i "_dns",		""				}, \
	{"wg" #i "_ka",			"0"				}, \
	{"wg" #i "_com",		"0"				}, \
	{"wg" #i "_lan",		"0"				},	/* push LANX for wg0 to peers: bit 0 = LAN0, bit 1 = LAN1, etc. */ \
	{"wg" #i "_rgw",		"0"				}, \
	{"wg" #i "_route",		""				}, \
	{"wg" #i "_peer_dns",		""				}, \
	{"wg" #i "_peers",		""				}, \
	{"wg" #i "_firewall",		"auto"				},	/* auto, custom */ \
	{"wg" #i "_nat",		"1"				}, \
	{"wg" #i "_fw",			"1"				}, \
	{"wg" #i "_rgwr",		"1"				}, \
	{"wg" #i "_routing_val",	""				}, \
	{"wg" #i "_prio",		""				},
#endif /* TCONFIG_WIREGUARD */

struct nvram_tuple router_defaults[] = {
	{ "restore_defaults",		"0"				},	/* Set to 0 to not restore defaults on boot */

	/* LAN H/W parameters */
	{ "lan_hwnames",		""				},	/* LAN driver names (e.g. et0) */
	{ "lan_hwaddr",			""				},	/* LAN interface MAC address */

	/* LAN TCP/IP parameters */
	{ "lan_dhcp",			"0"				},	/* DHCP client [0|1] - obtain a LAN (br0) IP via DHCP */
	{ "lan_proto",			"dhcp"				},	/* DHCP server [static|dhcp] */
	{ "lan_ipaddr",			"192.168.1.1"			},	/* LAN IP address */
	{ "lan_netmask",		"255.255.255.0"			},	/* LAN netmask */
	{ "lan_wins",			""				},	/* x.x.x.x x.x.x.x ... */
	{ "lan_domain",			""				},	/* LAN domain name */
	{ "lan_lease",			"86400"				},	/* LAN lease time in seconds */
	{ "lan_stp",			"0"				},	/* LAN spanning tree protocol */
	{ "lan_route",			""				},	/* Static routes (ipaddr:netmask:gateway:metric:ifname ...) */

	{ "lan_gateway",		"0.0.0.0"			},	/* LAN Gateway */
	{ "wl_wds_enable",		"0"				},	/* WDS Enable (0|1) */

	{ "lan_state",			"1"				},	/* Show Ethernet LAN ports state (0|1) */
	{ "lan_desc",			"1"				},	/* Show Ethernet LAN ports state (0|1) */
#ifndef TOMATO64
	{ "eth_desc",			""				},	/* Ethernet port custom descriptions (MAX_PORT_ID+1 entries, separated by %) */
#endif /* TOMATO64 */
#if defined(TOMATO64_BPIR3MINI) || defined(TOMATO64_R6S) || defined(TOMATO64_R5S) || defined(TOMATO64_R76S)
	{ "lan_invert",			"1"				},	/* Invert Ethernet LAN ports state (0|1) */
#else
	{ "lan_invert",			"0"				},	/* Invert Ethernet LAN ports state (0|1) */
#endif /* TOMATO64_BPIR3MINI || TOMATO64_R6S || TOMATO64_R5S || TOMATO64_R76S */

	{ "mwan_num",			"1"				},
	{ "mwan_init",			"0"				},
	{ "mwan_cktime",		"0"				},
	{ "mwan_ckdst",			"1.1.1.1,google.com"		},	/* target1,target2 */
	{ "mwan_debug",			"0"				},
	{ "mwan_tune_gc",		"0"				},	/* tune route cache for multiwan in load balancing */
	{ "mwan_state_init",		"1"				},	/* init wan state files with this value */
	{ "mwan_diff",			"200"				},	/* declare the minimum number of bytes indicating a working WAN (only for tracert) */
	{ "pbr_rules",			""				},

	/* WAN H/W parameters */
	{ "wan_hwname",			""				},	/* WAN driver name (e.g. et1) */
	{ "wan_hwaddr",			""				},	/* WAN interface MAC address */
	{ "wan_checker",		"1.0.0.1"			},	/* backup IP for connection checking */
	{ "wan_iface",			""				},
	{ "wan_ifname",			""				},
	{ "wan_ifnameX",		NULL				},	/* real wan if; see wan.c:start_wan */

	/* WAN TCP/IP parameters */
	{ "wan_proto",			"dhcp"				},	/* [static|dhcp|pppoe|disabled] */
	{ "wan_ipaddr",			"0.0.0.0"			},	/* WAN IP address */
	{ "wan_netmask",		"0.0.0.0"			},	/* WAN netmask */
	{ "wan_gateway",		"0.0.0.0"			},	/* WAN gateway */
	{ "wan_gateway_get",		"0.0.0.0"			},	/* default gateway for PPP */
	{ "wan_dns",			""				},	/* x.x.x.x x.x.x.x ... */
	{ "wan_dns_auto",		"1"				},	/* wan auto dns to 1 after reset */
	{ "wan_addget",			"0"				},
	{ "wan_weight",			"1"				},
#ifdef TCONFIG_USB
	{ "wan_hilink_ip",		"0.0.0.0"			},
	{ "wan_status_script",		"0"				},
#endif
	{ "wan_ckmtd",			"2"				},
	{ "wan_ck_pause",		"0"				},	/* skip mwwatchdog for this wan 0|1 */

#if defined(TCONFIG_DNSSEC) || defined(TCONFIG_STUBBY)
	{ "dnssec_enable",		"0"				},
#ifdef TCONFIG_STUBBY
	{ "dnssec_method",		"1"				},	/* 0=dnsmasq, 1=stubby, 2=server only */
#else
	{ "dnssec_method",		"0"				},	/* 0=dnsmasq, 1=stubby, 2=server only */
#endif
#endif /* TCONFIG_DNSSEC || TCONFIG_STUBBY */
#ifdef TCONFIG_DNSCRYPT
	{ "dnscrypt_proxy",		"0"				},
	{ "dnscrypt_priority",		"2"				},	/* 0=none, 1=strict-order, 2=no-resolv */
	{ "dnscrypt_port",		"40"				},	/* local port */
	{ "dnscrypt_resolver_data",	""				},	/* selected resolver at boot */
	{ "dnscrypt_resolver",		"opendns"			},	/* default resolver */
	{ "dnscrypt_log",		"6"				},	/* log level */
	{ "dnscrypt_manual",		"0"				},	/* Set manual resolver */
	{ "dnscrypt_update",		"0"				},
	{ "dnscrypt_provider_name",	""				},	/* Set manual provider name */
	{ "dnscrypt_provider_key",	""				},	/* Set manual provider key */
	{ "dnscrypt_resolver_address",	""				},	/* Set manual resolver address */
	{ "dnscrypt_ephemeral_keys",	"0"				},	/* Set manual ephemeral keys */
#endif /* TCONFIG_DNSCRYPT */
#ifdef TCONFIG_STUBBY
	{ "stubby_proxy",		"0"				},
	{ "stubby_priority",		"2"				},	/* 0=none, 1=strict-order, 2=no-resolv */
	{ "stubby_port",		"5453"				},	/* local port */
	{ "stubby_resolvers",		"<1.1.1.1>>cloudflare-dns.com><1.0.0.1>>cloudflare-dns.com>"},	/* default DoT resolvers */
	{ "stubby_force_tls13",		"0"				},	/* TLS version */
	{ "stubby_log",			"5"				},	/* log level */
	{ "stubby_custom",		""				},	/* custom config */
#endif /* TCONFIG_STUBBY */
#ifdef TCONFIG_CTRLD
	{ "ctrld_proxy",		"0"				},
	{ "ctrld_priority",		"2"				},	/* 0=none, 1=strict-order, 2=no-resolv */
	{ "ctrld_port",			"5354"				},
	{ "ctrld_protocol",		"doh"				},
	{ "ctrld_endpoint",		"https://1.1.1.1/dns-query"	},
	{ "ctrld_bootstrap_ip",		""				},
	{ "ctrld_ip_stack",		"v4"				},
	{ "ctrld_log",			"warn"				},
	{ "ctrld_filelog",		"0"				},	/* disabled by default */
#endif /* TCONFIG_CTRLD */
	{ "wan_wins",			""				},	/* x.x.x.x x.x.x.x ... */
	{ "wan_lease",			"86400"				},	/* WAN lease time in seconds */
	{ "wan_modem_ipaddr",		"0.0.0.0"			},	/* modem IP address (i.e. PPPoE bridged modem) */

	{ "wan_primary",		"1"				},	/* Primary wan connection */
	{ "wan_unit",			"0"				},	/* Last configured connection */

	/* DHCP server parameters */
	{ "dhcpd_startip",		"" 				},
	{ "dhcpd_endip",		"" 				},
	{ "dhcpd_ostatic",		"0"				},	/* ignore DHCP requests from unknown devices on LAN0 */
	{ "dhcp_lease",			"1440"				},	/* LAN lease time in minutes */
	{ "dhcp_moveip",		"0"				},	/* GUI helper for automatic IP change */
	{ "dhcp_domain",		"wan"				},	/* Use WAN domain name first if available (wan|lan) */
	{ "wan_routes",			""				},
	{ "wan_msroutes",		""				},

#ifdef TCONFIG_USB
	/* 3G/4G Modem */
	{ "wan_modem_pin",		""				},
	{ "wan_modem_dev",		"/dev/ttyUSB0"			},
	{ "wan_modem_init",		"*99#"				},
	{ "wan_modem_apn",		"internet"			},
	{ "wan_modem_speed",		"00"				},
	{ "wan_modem_band",		"7FFFFFFFFFFFFFFF"		},
	{ "wan_modem_roam",		"2"				},
	{ "wan_modem_type",		""				},
#endif /* TCONFIG_USB */

	/* PPPoE parameters */
	{ "wan_pppoe_ifname",		""				},	/* PPPoE enslaved interface */
	{ "wan_ppp_mru",		"1500"				},	/* Negotiate MRU to this value */
	{ "wan_ppp_mtu",		"1500"				},	/* Negotiate MTU to the smaller of this value or the peer MRU */
	{ "wan_ppp_ac",			""				},	/* PPPoE access concentrator name */
	{ "wan_ppp_static",		"0"				},	/* Enable / Disable Static IP */
	{ "wan_ppp_static_ip",		""				},	/* PPPoE Static IP */
	{ "wan_ppp_get_ac",		""				},	/* PPPoE Server ac name */
	{ "wan_ppp_get_srv",		""				},	/* PPPoE Server service name */

	{ "wan_ppp_username",		""				},	/* PPP username */
	{ "wan_ppp_passwd",		""				},	/* PPP password */
	{ "wan_ppp_idletime",		"5"				},	/* Dial on demand max idle time (mins) */
	{ "wan_ppp_demand",		"0"				},	/* Dial on demand */
	{ "wan_ppp_demand_dnsip",	"198.51.100.1"			},	/* IP to which DNS queries are sent to trigger Connect On Demand */
	{ "wan_ppp_redialperiod",	"20"				},	/* Redial Period (seconds) */
	{ "wan_ppp_service",		""				},	/* PPPoE service name */
	{ "wan_ppp_custom",		""				},	/* PPPD additional options */
#ifndef TCONFIG_OPTIMIZE_SIZE_MORE
	{ "wan_ppp_mlppp",		"0"				},	/* PPPoE single line MLPPP */
#endif
	{ "wan_pppoe_lei",		"10"				},
	{ "wan_pppoe_lef",		"5"				},

#ifdef TCONFIG_IPV6
	/* IPv6 parameters */
	{ "ipv6_service",		""				},	/* [''|native|native-pd|6to4|sit|other] */
#ifdef TCONFIG_RTNPLUS /* RT-N+ */
	{ "ipv6_debug",			"0"				},	/* enable/show debug infos */
#endif
	{ "ipv6_duid_type",		"3"				},	/* see RFC8415 Section 11; DUID-LLT = 1, DUID-EN = 2, DUID-LL = 3 (default), DUID-UUID = 4 */
	{ "ipv6_ia_na_id",		"0"				},	/* default 0 - Allow to adjust it for some special providers! */
	{ "ipv6_ia_pd_id",		"0"				},	/* default 0 - Allow to adjust it for some special providers! */
	{ "ipv6_prefix",		""				},	/* The global-scope IPv6 prefix to route/advertise */
	{ "ipv6_prefix_length",		"64"				},	/* The bit length of the prefix. Used by dhcp6c. For radvd, /64 is always assumed. */
	{ "ipv6_rtr_addr",		""				},	/* defaults to $ipv6_prefix::1 */
	{ "ipv6_radvd",			"1"				},	/* Enable Router Advertisement (radvd) */
	{ "ipv6_dhcpd",			"1"				},	/* Enable DHCPv6 */
	{ "ipv6_lease_time",		"12"				},	/* DHCP IPv6 default lease time in hours */
	{ "ipv6_accept_ra",		"1"				},	/* Enable Accept RA on WAN (bit 0) and/or LAN (bit 1) interfaces (br0...br3 if available) */
	{ "ipv6_fast_ra",		"0"				},	/* Enable fast RA option --> send frequent RAs */
	{ "ipv6_ifname",		"six0"				},	/* The interface facing the rest of the IPv6 world */
	{ "ipv6_tun_v4end",		"0.0.0.0"			},	/* Foreign IPv4 endpoint of SIT tunnel */
	{ "ipv6_relay",			"1"				},	/* Foreign IPv4 endpoint host of SIT tunnel 192.88.99.? */
	{ "ipv6_tun_addr",		""				},	/* IPv6 address to assign to local tunnel endpoint */
	{ "ipv6_tun_addrlen",		"64"				},	/* CIDR prefix length for tunnel's IPv6 address */
	{ "ipv6_tun_mtu",		"0"				},	/* Tunnel MTU, 0 for default */
	{ "ipv6_tun_ttl",		"255"				},	/* Tunnel TTL */
	{ "ipv6_dns",			""				},	/* DNS server(s) IPs */
	{ "ipv6_get_dns",		""				},	/* DNS IP address which get by dhcp6c */
	{ "ipv6_dns_lan",		""				},	/* DNS Server (option6 dnsmasq) */
	{ "ipv6_6rd_prefix",		"2602:100::"			},	/* 6RD prefix (Charter) */
	{ "ipv6_6rd_prefix_length",	"32"				},	/* 6RD prefix length (32-62) checkme */
	{ "ipv6_6rd_borderrelay",	"68.113.165.1"			},	/* 6RD border relay address */
	{ "ipv6_6rd_ipv4masklen",	"0"				},	/* 6RD IPv4 mask length (0-30) checkme */
	{ "ipv6_vlan",			"0"				},	/* Enable IPv6 on LAN1 (bit 0) and/or LAN2 (bit 1) and/or LAN3 (bit 2) */
	{ "ipv6_isp_opt",		"0"				},	/* see router/rc/wan.c --> add default route ::/0 */
	{ "ipv6_pdonly",		"0"				},	/* Request DHCPv6 Prefix Delegation Only */
	{ "ipv6_rapid_commit",		"0"				},	/* DHCP6 client - shorten the address assignment process from a 4-message to a 2-message exchange; default: off --> can cause problems and must be support by the server */
	{ "ipv6_pd_norelease",		"0"				},	/* DHCP6 client - no prefix/address release on exit */
	{ "ipv6_wan_addr",		""				},	/* Static IPv6 WAN Address */
	{ "ipv6_prefix_len_wan",	"64"				},	/* Static IPv6 WAN Prefix Length */
	{ "ipv6_isp_gw",		""				},	/* Static IPv6 ISP Gateway */
	{ "ipv6_llremote_custom",	""				},	/* DHCPv6 PD user defined Gateway - used for default route, usually fe80:: (until provided via IPv6 RAs) */
#endif /* TCONFIG_IPV6 */

#ifdef TCONFIG_FANCTRL
	{ "fanctrl_dutycycle",		"0"				},
#endif

	/* Wireless parameters */
	{ "wl_ifname",			""				},	/* Interface name */
	{ "wl_hwaddr",			""				},	/* MAC address */
#ifdef TCONFIG_RTNPLUS /* RT-N+ */
	{ "wl_clap_hwaddr",		""				},	/* ap mac addr for the FT client (sta/psta/wet) to connect to (default "empty" / not needed) */
#endif
#ifdef TCONFIG_BCMARM
	{ "wl_phytype",			"n"				},	/* Current wireless band ("a" (5 GHz), "b" (2.4 GHz), or "g" (2.4 GHz)) */
#else
	{ "wl_phytype",			"b"				},	/* Current wireless band ("a" (5 GHz), "b" (2.4 GHz), or "g" (2.4 GHz)) */
#endif
	{ "wl_corerev",			""				},	/* Current core revision */
	{ "wl_phytypes",		""				},	/* List of supported wireless bands (e.g. "ga") */
	{ "wl_radioids",		""				},	/* List of radio IDs */
#ifndef TOMATO64_BCM53XX
	{ "wl_ssid",			"FreshTomato24"			},	/* Service set ID (network name) */
#ifdef TCONFIG_AC3200
	{ "wl0_ssid",			"FreshTomato24"			},	/* Service set ID (network name) */
	{ "wl1_ssid",			"FreshTomato50-1"		},
	{ "wl2_ssid",			"FreshTomato50-2"		},
#else
	{ "wl1_ssid",			"FreshTomato50"			},
#endif
#else
	/* same Wi-Fi defaults as the other Tomato64 devices, on every radio */
	{ "wl_ssid",			"Tomato64"			},	/* Service set ID (network name) */
	{ "wl1_ssid",			"Tomato64"			},
#endif /* TOMATO64_BCM53XX */
	{ "wl_country_code",		""				},	/* Country (default obtained from driver) */
#ifdef TCONFIG_RTNPLUS /* RT-N+ */
	{ "wl_country_rev", 		""				},	/* Regrev Code (default obtained from driver) */
#endif
	{ "wl_radio",			"1"				},	/* Enable (1) or disable (0) radio */
	{ "wl1_radio",			"1"				},	/* Enable (1) or disable (0) radio */
#ifdef TCONFIG_AC3200
	{ "wl2_radio",			"1"				},	/* Enable (1) or disable (0) radio */
#endif
	{ "wl_closed",			"0"				},	/* Closed (hidden) network */
	{ "wl_ap_isolate",		"0"				},	/* AP isolate mode */
	{ "wl_mode",			"ap"				},	/* AP mode (ap|sta|wds) */
#ifdef TCONFIG_RTNPLUS /* RT-N+ */
	{ "wl_lazywds",			"0"				},	/* Enable "lazy" WDS mode (0|1) */
#else
	{ "wl_lazywds",			"1"				},	/* Enable "lazy" WDS mode (0|1) */
#endif
	{ "wl_wds",			""				},	/* xx:xx:xx:xx:xx:xx ... */
	{ "wl_wds_timeout",		"1"				},	/* WDS link detection interval defualt 1 sec */
	{ "wl_wep",			"disabled"			},	/* WEP data encryption (enabled|disabled) */
	{ "wl_auth",			"0"				},	/* Shared key authentication optional (0) or required (1) */
	{ "wl_key",			"1"				},	/* Current WEP key */
	{ "wl_key1",			""				},	/* 5/13 char ASCII or 10/26 char hex */
	{ "wl_key2",			""				},	/* 5/13 char ASCII or 10/26 char hex */
	{ "wl_key3",			""				},	/* 5/13 char ASCII or 10/26 char hex */
	{ "wl_key4",			""				},	/* 5/13 char ASCII or 10/26 char hex */
	{ "wl_channel",			"6"				},	/* Channel number */
#ifdef TCONFIG_RTNPLUS /* RT-N+ */
	{ "wl_assoc_retry_max", 	"3"				},	/* Non-zero limit for association retries */
#else
	{ "wl1_channel",		"0"				},
#endif
	{ "wl_rate",			"0"				},	/* Rate (bps, 0 for auto) */
	{ "wl_mrate",			"0"				},	/* Mcast Rate (bps, 0 for auto) */
	{ "wl_rateset",			"default"			},	/* "default" or "all" or "12" */
	{ "wl_frag",			"2346"				},	/* Fragmentation threshold */
	{ "wl_rts",			"2347"				},	/* RTS threshold */
	{ "wl_dtim",			"1"				},	/* DTIM period (3.11.5) - it is best value for WiFi test */
	{ "wl_bcn",			"100"				},	/* Beacon interval */
	{ "wl_plcphdr",			"long"				},	/* 802.11b PLCP preamble type */
	{ "wl_net_mode",		"mixed"				},	/* Wireless mode (mixed|g-only|b-only|disable) */
	{ "wl_gmode",			"1"				},	/* 54g mode */
	{ "wl_gmode_protection",	"off"				},	/* 802.11g RTS/CTS protection (off|auto) */
#if !defined(CONFIG_BCMWL6) /* only mips RT AND RT-N */
	{ "wl_afterburner",		"off"				},	/* AfterBurner */
#endif
	{ "wl_frameburst",		"off"				},	/* BRCM Frambursting mode (off|on) */
	{ "wl_wme",			"auto"				},	/* WME mode (auto|off|on) */
#ifndef TCONFIG_BCMARM
	{ "wl1_wme",			"auto"				},	/* WME mode (auto|off|on) */
#endif
	{ "wl_antdiv",			"-1"				},	/* Antenna Diversity (-1|0|1|3) */
	{ "wl_infra",			"1"				},	/* Network Type (BSS/IBSS) */
	{ "wl_btc_mode",		"0"				},	/* BT Coexistence Mode */
	{ "wl_sta_retry_time",		"5"				},	/* Seconds between association attempts (0 to disable retries) */
	{ "wl_mitigation",		"0"				},	/* Non-AC Interference Mitigation Mode (0|1|2|3|4) */
#ifdef TCONFIG_BCMARM
	{ "wl_mitigation_ac",		"0"				},	/* AC Interference Mitigation Mode (bit mask (3 bits), values from 0 to 7); 0 == disabled */
	{ "wl_optimizexbox",		"0"				},	/* Optimize WiFi packet for Xbox; wl driver default setting: ldpc_cap is set to 1 (optimizexbox = 0) */
#endif
	{ "wl_passphrase",		""				},	/* Passphrase */
	{ "wl_wep_bit",			"128"				},	/* WEP encryption [64 | 128] */
	{ "wl_wep_buf",			""				},	/* save all settings for web */
	{ "wl_wep_gen",			""				},	/* save all settings for generate button */
	{ "wl_wep_last",		""				},	/* Save last wl_wep mode */

	{ "wl_vifs",			""				},	/* multiple/virtual BSSIDs */

	/* WPA parameters */
#ifndef TOMATO64_BCM53XX
	{ "wl_security_mode",		"disabled"			},	/* WPA mode (disabled|radius|wpa_personal|wpa_enterprise|wep|wpa2_personal|wpa2_enterprise) for WEB */
#else
	{ "wl_security_mode",		"wpa2_personal"			},	/* WPA mode (disabled|radius|wpa_personal|wpa_enterprise|wep|wpa2_personal|wpa2_enterprise) for WEB */
#endif /* TOMATO64_BCM53XX */
	{ "wl_auth_mode",		"none"				},	/* Network authentication mode (radius|none) */
#ifndef TOMATO64_BCM53XX
	{ "wl_wpa_psk",			""				},	/* WPA pre-shared key */
#else
	{ "wl_wpa_psk",			"glmt6000"			},	/* WPA pre-shared key */
#endif /* TOMATO64_BCM53XX */
	{ "wl_wpa_gtk_rekey",		"3600"				},	/* WPA GTK rekey interval; default: 3600 sec; 0 - disabled; range 1 sec up to 30 days (2592000 sec) */
	{ "wl_radius_ipaddr",		""				},	/* RADIUS server IP address */
	{ "wl_radius_key",		""				},	/* RADIUS shared secret */
	{ "wl_radius_port",		"1812"				},	/* RADIUS server UDP port */
	{ "wl_crypto",			"aes"				},	/* WPA data encryption */
	{ "wl_net_reauth",		"36000"				},	/* Network Re-auth/PMK caching duration */
#ifndef TOMATO64_BCM53XX
	{ "wl_akm",			""				},	/* WPA akm list */
#else
	{ "wl_akm",			"psk2"				},	/* WPA akm list */
#endif /* TOMATO64_BCM53XX */
#ifdef TCONFIG_BCMARM
	{ "wl_mfp",			"0"				},	/* Protected Management Frames: 0 - Disable, 1 - Capable, 2 - Required */
#endif
	/* WME parameters (cwmin cwmax aifsn txop_b txop_ag adm_control oldest_first) */
	/* EDCA parameters for STA */
	{ "wl_wme_sta_bk",		"15 1023 7 0 0 off off"		},	/* WME STA AC_BK paramters */
	{ "wl_wme_sta_be",		"15 1023 3 0 0 off off"		},	/* WME STA AC_BE paramters */
	{ "wl_wme_sta_vi",		"7 15 2 6016 3008 off off"	},	/* WME STA AC_VI paramters */
	{ "wl_wme_sta_vo",		"3 7 2 3264 1504 off off"	},	/* WME STA AC_VO paramters */

	/* EDCA parameters for AP */
	{ "wl_wme_ap_bk",		"15 1023 7 0 0 off off"		},	/* WME AP AC_BK paramters */
	{ "wl_wme_ap_be",		"15 63 3 0 0 off off"		},	/* WME AP AC_BE paramters */
	{ "wl_wme_ap_vi",		"7 15 1 6016 3008 off off"	},	/* WME AP AC_VI paramters */
	{ "wl_wme_ap_vo",		"3 7 1 3264 1504 off off"	},	/* WME AP AC_VO paramters */

	{ "wl_wme_no_ack",		"off"				},	/* WME No-Acknowledgmen mode */
	{ "wl_wme_apsd",		"on"				},	/* WME APSD mode */
	{ "wl_wme_bss_disable",		"0"				},	/* WME BSS disable advertising (off|on) */

	/* Per AC Tx parameters */
	{ "wl_wme_txp_be",		"7 3 4 2 0"			},	/* WME AC_BE Tx parameters */
	{ "wl_wme_txp_bk",		"7 3 4 2 0"			},	/* WME AC_BK Tx parameters */
	{ "wl_wme_txp_vi",		"7 3 4 2 0"			},	/* WME AC_VI Tx parameters */
	{ "wl_wme_txp_vo",		"7 3 4 2 0"			},	/* WME AC_VO Tx parameters */

	{ "wl_unit",			"0"				},	/* Last configured interface */
#ifdef TCONFIG_BCMARM
	{ "wl_subunit",			"-1"				},
	{ "wl_vifnames", 		""				},	/* Virtual Interface Names */
#endif
	{ "wl_mac_deny",		""				},	/* filter MAC */

	{ "wl_leddc",			"0x640000"			},	/* 100% duty cycle for LED on router (WLAN LED fix for some routers) */
	{ "wl_bss_enabled",		"1"				},	/* Service set Enable (1) or disable (0) radio */
	{ "wl_reg_mode",		"off"				},	/* Regulatory: 802.11H(h)/802.11D(d)/off(off) */
	{ "wl_nmode",			"-1"				},	/* N-mode */
	{ "wl_nband",			"2"				},	/* 2 - 2.4GHz, 1 - 5GHz, 0 - Auto */
#ifdef TCONFIG_AC3200
	{ "wl1_nband",			"1"				},
	{ "wl2_nband",			"1"				},
#else
	{ "wl1_nband",			"1"				},
#endif
	{ "wl_nmcsidx",			"-1"				},	/* MCS Index for N - rate */
	{ "wl_nreqd",			"0"				},	/* Require 802.11n support */
#ifdef TCONFIG_BCMARM
	{ "wl_vreqd",			"1"				},	/* Require 802.11ac support */
#endif
	{ "wl_nbw",			"40"				},	/* BW: 20 / 40 MHz */
	{ "wl_nbw_cap",			"1"				},	/* BW: def 20inB and 40inA */
	{ "wl_mimo_preamble",		"mm"				},	/* 802.11n Preamble: mm/gf/auto/gfbcm */
#ifdef TCONFIG_RTNPLUS /* RT-N+ */
	{ "wl_nctrlsb",			"lower"				},	/* N-CTRL SB (none/lower/upper) */
#else
	{ "wl_nctrlsb",			"upper"				},	/* N-CTRL SB (none/lower/upper) */
#endif
	{ "wl_nmode_protection",	"off"				},	/* 802.11n RTS/CTS protection (off|auto) */
	{ "wl_rxstreams",		"0"				},	/* 802.11n Rx Streams, 0 is invalid, WLCONF will change it to a radio appropriate default */
	{ "wl_txstreams",		"0"				},	/* 802.11n Tx Streams 0, 0 is invalid, WLCONF will change it to a radio appropriate default */
	{ "wl_dfs_preism",		"60"				},	/* 802.11H pre network CAC time */
	{ "wl_dfs_postism",		"60"				},	/* 802.11H In Service Monitoring CAC time */
#ifndef CONFIG_BCMWL6 /* following radar thrs params are not valid and not complete for SDK6 (and up) */
	{ "wl_radarthrs",		"1 0x6c0 0x6e0 0x6bc 0x6e0 0x6ac 0x6cc 0x6bc 0x6e0" },	/* Radar thrs params format: version thresh0_20 thresh1_20 thresh0_40 thresh1_40 */
#endif
	{ "wl_bcn_rotate",		"1"				},	/* Beacon rotation */
	{ "wl_vlan_prio_mode",		"off"				},	/* VLAN Priority support */
	{ "wl_obss_coex",		"0"				},	/* OBSS Coexistence (0|1): when enabled, channel width is forced to 20MHz */

#ifdef TCONFIG_WLCONF_VHT /* prepare for future change; right now we use wl util to apply it */
	{ "wl_vht_features",		"-1"				},	/* VHT features */
	{ "wl_vhtmode",			"-1"				},	/* VHT mode */
#endif /* TCONFIG_WLCONF_VHT */

#ifdef TCONFIG_EMF
	{ "emf_entry",			""				},	/* Static MFDB entry (mgrp:if) */
	{ "emf_uffp_entry",		""				},	/* Unreg frames forwarding ports */
	{ "emf_rtport_entry",		""				},	/* IGMP frames forwarding ports */
	{ "emf_enable",			"0"				},	/* Disable EMF by default */
#ifdef TCONFIG_BCMARM
	{ "wl_igs",			"0"				},	/* BCM: wl_wmf_bss_enable */
	{ "wl_wmf_ucigmp_query", 	"0"				},	/* Disable Converting IGMP Query to ucast (default) */
	{ "wl_wmf_mdata_sendup", 	"0"				},	/* Disable Sending Multicast Data to host (default) */
	{ "wl_wmf_ucast_upnp", 		"0"				},	/* Disable Converting upnp to ucast (default) */
	{ "wl_wmf_igmpq_filter", 	"0"				},	/* Disable igmp query filter */
#endif
#endif /* TCONFIG_EMF */

#ifdef CONFIG_BCMWL5
	/* AMPDU */
	{ "wl_ampdu",			"auto"				},	/* Default AMPDU setting */
	{ "wl_ampdu_rtylimit_tid",	"5 5 5 5 5 5 5 5"		},	/* Default AMPDU retry limit per-tid setting */
	{ "wl_ampdu_rr_rtylimit_tid",	"2 2 2 2 2 2 2 2"		},	/* Default AMPDU regular rate retry limit per-tid setting */
	{ "wl_amsdu",			"auto"				},	/* Default AMSDU setting */
	/* power save */
#ifdef TCONFIG_BCMWL6
	{ "wl_bss_opmode_cap_reqd",	"0"				},	/* 0 = no requirements on joining devices */
										/* 1 = client must advertise ERP / 11g cap. to be able to join */
										/* 2 = client must advertise HT / 11n cap. to be able to join */
										/* 3 = client must advertise VHT / 11ac cap. to be able to join */
#endif
#ifdef TCONFIG_ROAM
	{ "wl_user_rssi",		"0"				},	/* roaming assistant: disabled by default, GUI setting range: -90 ~ -45 */
#ifdef TCONFIG_BCMARM
	{ "rast_idlrt",			"2"				},	/* roaming assistant: idle rate (Kbps) - default: 2 */
#endif
#endif /* TCONFIG_ROAM */
	{ "wl_rxchain_pwrsave_enable",	"0"				},	/* Rxchain powersave enable */
	{ "wl_rxchain_pwrsave_quiet_time","1800"			},	/* Quiet time for power save */
	{ "wl_rxchain_pwrsave_pps",	"10"				},	/* Packets per second threshold for power save */
	{ "wl_radio_pwrsave_enable",	"0"				},	/* Radio powersave enable */
	{ "wl_radio_pwrsave_quiet_time","1800"				},	/* Quiet time for power save */
	{ "wl_radio_pwrsave_pps",	"10"				},	/* Packets per second threshold for power save */
#ifdef TCONFIG_RTNPLUS /* RT-N+ */
	{ "wl_rxchain_pwrsave_stas_assoc_check", "1"			},	/* STAs associated before powersave */
	{ "wl_radio_pwrsave_level",	"0"				},	/* Radio power save level */
	{ "wl_radio_pwrsave_stas_assoc_check", "1"			},	/* STAs associated before powersave */
	{ "acs_mode",			"legacy"			},	/* Legacy mode if ACS is enabled */
	{ "acs_2g_ch_no_restrict",	"1"				},	/* 0: only pick from channel 1, 6, 11 */
	{ "acs_no_restrict_align",	"1"				},	/* 0: only aligned chanspec(few) can be picked (non-20Hz) */
#else
	{ "wl_radio_pwrsave_on_time",	"50"				},	/* Radio on time for power save */
#endif
	/* misc */
	{ "wl_wmf_bss_enable",		"0"				},	/* Wireless Multicast Forwarding Enable/Disable */
	{ "wl_rifs_advert",		"auto"				},	/* RIFS mode advertisement */
	{ "wl_stbc_tx",			"auto"				},	/* Default STBC TX setting */
#ifdef TCONFIG_RTNPLUS /* RT-N+ */
	{ "wl_stbc_rx", 		"1"				},	/* Default STBC RX setting */
#endif
	{ "wl_mcast_regen_bss_enable",	"1"				},	/* MCAST REGEN Enable/Disable */
#endif /* CONFIG_BCMWL5 */

#ifdef TCONFIG_BCMARM
#ifdef TCONFIG_BCMWL6
	{ "wl_ack_ratio",		"0"				},
	{ "wl_ampdu_mpdu",		"0"				},
	{ "wl_ampdu_rts",		"1"				},
	{ "dpsta_ifnames",		""				},
	{ "dpsta_policy",		"1"				},
	{ "dpsta_lan_uif",		"1"				},
#ifdef TRAFFIC_MGMT_RSSI_POLICY
	{ "wl_trf_mgmt_rssi_policy", 	"0"				},	/* Disable RSSI (default) */
#endif /* TRAFFIC_MGMT */
	{ "wl_psta_inact", 		"0"				},	/* (Media Bridge) PSTA inactivity timer (wl driver default is: 600 for SDK6 / SDK7 / SDK714) */
	{ "wl_atf",			"0"				},	/* Air Time Fairness support on = 1, off = 0 (default: off) */
	{ "wl_turbo_qam",		"1"				},	/* turbo qam on = 1 , off = 0 */
	{ "wl_txbf",			"1"				},	/* Explicit Beamforming on = 1 , off = 0 (default: on) */
	{ "wl_txbf_bfr_cap",		"1"				},	/* for Explicit Beamforming on = 1 , off = 0 (default: on - sync with wl_txbf), 2 for mu-mimo case */
	{ "wl_txbf_bfe_cap",		"1"				},	/* for Explicit Beamforming on = 1 , off = 0 (default: on - sync with wl_txbf), 2 for mu-mimo case */
#ifdef TCONFIG_BCM714
	{ "wl_mu_features", 		"0"				},	/* mu_features=0x8000 when mu-mimo enabled */
	{ "wl_mumimo", 			"0"				},	/* mumimo on = 1, off = 0 */
#endif /* TCONFIG_BCM714 */
	{ "wl_itxbf",			"1"				},	/* Universal/Implicit Beamforming on = 1 , off = 0 (default: on) */
	{ "wl_txbf_imp",		"1"				},	/* for Universal/Implicit Beamforming on = 1 , off = 0 (default: on - sync with wl_itxbf) */
#endif /* TCONFIG_BCMWL6 */
#ifdef TCONFIG_BCMBSD
	{ "smart_connect_x", 		"0"				},	/* 0 = off, 1 = on (all-band), 2 = 5 GHz only! (no support, maybe later) */
	/* all other bsd_xyz variables, see bsd_defaults */
#endif /* TCONFIG_BCMBSD */

#ifdef TCONFIG_BCM7
	{ "wl_probresp_mf",		"0"				},	/* MAC filter based probe response */
#endif
	{ "wl_probresp_sw",		"0"				},	/* SW probe response - ON (1) or Off (0) ==> turn On with wireless band steering otherwise Off (default 0) */
#endif /* TCONFIG_BCMARM */

	{ "wan_ppp_get_ip",		""				},	/* IP Address assigned by PPTP/L2TP server */

	/* for firewall */
	{ "wan_pptp_server_ip",		""				},	/* as same as WAN gateway */
	{ "wan_pptp_dhcp",		"0"				},
	{ "wan_mtu_enable",		"0"				},	/* WAN MTU [1|0] */
	{ "wan_mtu",			"1500"				},	/* Negotiate MTU to the smaller of this value or the peer MRU */
	{ "wan_l2tp_server_ip",		""				},	/* L2TP auth server (IP Address) */

/* misc */
	{ "wl_tnoise",			"-99"				},
	{ "led_override",		""				},
	{ "btn_override",		""				},
	{ "btn_reset",			""				},
	{ "env_path",			""				},
	{ "manual_boot_nv",		"0"				},
	{ "t_fix1",			""				},

/* GMAC3 variables */
#ifdef TCONFIG_BCM714
	{ "stop_gmac3",			"1"				},	/* disable gmac3 (blackbox!) - variant 1 */
	{ "stop_gmac3_new",		"1"				},	/* disable gmac3 (blackbox!) - variant 2 */
	{ "disable_gmac3_force",	"1"				},	/* disable gmac3 (blackbox!) - variant 3 */
	{ "gmac3_enable",		"0"				},
	{ "bhdr_enable",		"0"				},
#endif /* TCONFIG_BCM714 */

/* basic-ddns */
	{ "ddnsx0",			""				},
	{ "ddnsx1",			""				},
#if DDNS_MAX > 2
	{ "ddnsx2",			""				},
	{ "ddnsx3",			""				},
#endif
	{ "ddnsx0_ip",			"wan"				},
	{ "ddnsx1_ip",			"wan"				},
#if DDNS_MAX > 2
	{ "ddnsx2_ip",			"wan"				},
	{ "ddnsx3_ip",			"wan"				},
#endif
	{ "ddnsx0_cache",		""				},
	{ "ddnsx1_cache",		""				},
#if DDNS_MAX > 2
	{ "ddnsx2_cache",		""				},
	{ "ddnsx3_cache",		""				},
#endif
	{ "ddnsx0_save",		"1"				},
	{ "ddnsx1_save",		"1"				},
#if DDNS_MAX > 2
	{ "ddnsx2_save",		"1"				},
	{ "ddnsx3_save",		"1"				},
#endif
	{ "ddnsx0_refresh",		"28"				},
	{ "ddnsx1_refresh",		"28"				},
#if DDNS_MAX > 2
	{ "ddnsx2_refresh",		"28"				},
	{ "ddnsx3_refresh",		"28"				},
#endif
	{ "ddnsx0_cktime",		"10"				},
	{ "ddnsx1_cktime",		"10"				},
#if DDNS_MAX > 2
	{ "ddnsx2_cktime",		"10"				},
	{ "ddnsx3_cktime",		"10"				},
#endif
	{ "ddnsx0_opendns",		"0"				},	/* enable opendns as DNS for Dynamic DNS Client 1: bit 0 = WAN0, bit 1 = WAN1, bit 2 = WAN2, bit 3 = WAN3 */
	{ "ddnsx1_opendns",		"0"				},	/* enable opendns as DNS for Dynamic DNS Client 2: bit 0 = WAN0, bit 1 = WAN1, bit 2 = WAN2, bit 3 = WAN3 */
#if DDNS_MAX > 2
	{ "ddnsx2_opendns",		"0"				},	/* enable opendns as DNS for Dynamic DNS Client 3: bit 0 = WAN0, bit 1 = WAN1, bit 2 = WAN2, bit 3 = WAN3 */
	{ "ddnsx3_opendns",		"0"				},	/* enable opendns as DNS for Dynamic DNS Client 4: bit 0 = WAN0, bit 1 = WAN1, bit 2 = WAN2, bit 3 = WAN3 */
#endif
	{ "ddnsx_custom_if",		"br0"				},

/* basic-ident */
	{ "router_name",		"Tomato64"			},
	{ "wan_hostname",		"unknown"			},
	{ "wan_domain",			""				},

/* basic-time */
	{ "tm_sel",			"CET-1CEST,M3.5.0/2,M10.5.0/3"	},
	{ "tm_tz",			"CET-1CEST,M3.5.0/2,M10.5.0/3"	},
	{ "tm_dst",			"1"				},
	{ "ntp_updates",		"1"				},
	{ "ntp_server",			"0.europe.pool.ntp.org 1.europe.pool.ntp.org 2.europe.pool.ntp.org" },
	{ "ntp_ready",			"0"				},
	{ "ntpd_enable",		"0"				},
	{ "ntpd_server_redir",		"0"				},

/* basic-static */
	{ "dhcpd_static",		""				},

/* basic-wfilter */
	{ "wl_maclist",			""				},	/* xx:xx:xx:xx:xx:xx ... */
	{ "wl_macmode",			"disabled"			},	/* "allow" only, "deny" only, or "disabled" (allow all) */
	{ "macnames",			""				},

/* advanced-ctnf */
#ifndef TOMATO64
	{ "ct_tcp_timeout",		""				},
	{ "ct_udp_timeout",		""				},
#else
	{ "ct_tcp_timeout",		"0 1200 120 60 120 120 10 60 30 0"	},
	{ "ct_udp_timeout",		"30 180"			},
#endif /* TOMATO64 */
	{ "ct_timeout",			""				},
	{ "ct_max",			""				},
	{ "ct_hashsize",		"2048"				},
	{ "nf_ttl",			"0"				},
#ifndef TOMATO64
#ifdef TCONFIG_L7
	{ "nf_l7in",			"1"				},
#endif
#else
	{ "nf_ndpi_in",			"1"				},
#endif /* TOMATO64 */
	{ "nf_sip",			"0"				},
	{ "nf_rtsp",			"0"				},
	{ "nf_pptp",			"1"				},
	{ "nf_h323",			"1"				},
	{ "nf_ftp",			"1"				},
	{ "fw_nat_tuning",		"0"				},	/* tcp/udp buffers: 0 - small (default), 1 - medium, 2 - large */

/* advanced-adblock */
#ifdef TCONFIG_ADBLOCK
	{ "adblock_enable",		"0"				},
#if defined(TCONFIG_NVRAM_32K) || defined(TCONFIG_OPTIMIZE_SIZE_MORE)
	{ "adblock_blacklist",		""				},
#else
	{ "adblock_blacklist",		"1<https://winhelp2002.mvps.org/hosts.txt<>1<https://adaway.org/hosts.txt<>1<http://raw.githubusercontent.com/evankrob/hosts-filenetrehost/master/ad_servers.txt<>1<https://pgl.yoyo.org/adservers/serverlist.php?hostformat=hosts&mimetype=plaintext<>1<https://raw.githubusercontent.com/StevenBlack/hosts/master/hosts<Steven Black list>1<https://raw.githubusercontent.com/hoshsadiq/adblock-nocoin-list/master/hosts.txt<cryptomining>0<https://someonewhocares.org/hosts/zero/hosts<>0<https://raw.githubusercontent.com/crazy-max/WindowsSpyBlocker/master/data/hosts/spy.txt<Windows 10>0<https://sysctl.org/cameleon/hosts<>0<https://hostsfile.mine.nu/Hosts<very large list>0<https://raw.github.com/notracking/hosts-blocklists/master/hostnames.txt<very large list>0<https://raw.githubusercontent.com/oneoffdallas/dohservers/master/list.txt<DoH servers>"},
#endif
	{ "adblock_blacklist_custom",	""				},
	{ "adblock_whitelist",		""				},
	{ "adblock_logs",		"3"				},
	{ "adblock_limit",		""				},
	{ "adblock_path",		""				},
#endif /* TCONFIG_ADBLOCK */

/* advanced-mac */
	{ "wan_mac",			""				},
	{ "wl_macaddr",			""				},

/* advanced-misc */
	{ "boot_wait",			"on"				},
#ifdef TCONFIG_BCMARM
	{ "wait_time",			"3"				},
#else
	{ "wait_time",			"5"				},
#endif
	{ "wan_speed",			"4"				},	/* 0=10 Mb Full, 1=10 Mb Half, 2=100 Mb Full, 3=100 Mb Half, 4=Auto */
	{ "jumbo_frame_enable",		"0"				},	/* Jumbo Frames support (for RT-N16/WNR3500L) */
	{ "jumbo_frame_size",		"2000"				},
#ifdef CONFIG_BCMWL5
	{ "ctf_disable",		"1"				},
#endif
#ifdef TCONFIG_BCMFA
	{ "ctf_fa_mode",		"0"				},
#endif
#ifdef TCONFIG_BCMNAT
	{ "bcmnat_disable",		"1"				},
#endif
#ifdef TCONFIG_BCMARM
	{ "porthealth_cfg",		""				},
#endif
#ifdef TOMATO64
	{ "zram_enable",		"0"				},
	{ "zram_size",			"0"				},	/* 0 = auto (50% of RAM) */
	{ "zram_priority",		"100"				},
	{ "zram_comp_algo",		"lz4"				},
	{ "cpu_governor",		""				},	/* empty = use kernel default */
#endif /* TOMATO64 */

/* advanced-dhcpdns */
	{ "dhcpd_dmdns",		"1"				},
	{ "dhcpd_slt",			"0"				},
	{ "dhcpd_gwmode",		""				},
	{ "dhcpd_lmax",			""				},
	{ "dns_intcpt",			"0"				},
	{ "dhcpc_minpkt",		"1"				},
	{ "dhcpc_custom",		""				},
	{ "dns_norebind",		"1"				},
	{ "dns_fwd_local",		"0"				},
	{ "dns_priv_override",		"0"				},
	{ "dns_block_dotq",		"0"				},
	{ "dnsmasq_debug",		"0"				},
	{ "dnsmasq_custom",		""				},
	{ "dnsmasq_static_only",	"0"				},
	{ "dnsmasq_q",			"0"				},	/* Bit0=quiet-dhcp, 1=dhcp6, 2=ra */
	{ "dnsmasq_gen_names",		"0"				},
	{ "dnsmasq_edns_size",		"1232"				},	/* dnsmasq EDNS packet size */
	{ "dnsmasq_safe",		"0"				},	/* should dnsmasq starts in safe mode? (without custom config and /etc/dnsmasq.custom file */
	{ "dnsmasq_norestart",		"0"				},	/* to disable periodic checking if dnsmasq is up via check_services() */
#ifdef TCONFIG_TOR
	{ "dnsmasq_onion_support",	"0"				},
#endif
#ifdef TCONFIG_USB_EXTRAS
	{ "dnsmasq_tftp",		"0"				},
	{ "dnsmasq_tftp_path",		""				},
	{ "dnsmasq_pxelan",		"0"				},
#endif
#ifdef TCONFIG_MDNS
	{ "mdns_enable",		"0"				},
	{ "mdns_reflector",		"1"				},
	{ "mdns_debug",			"0"				},
#endif

/* advanced-firewall */
	{ "nf_loopback",		"0"				},
	{ "fw_strict_input",		"1"				},	/* block inter-bridge access to router IPs */
	{ "block_wan",			"1"				},	/* block inbound icmp */
	{ "block_wan_limit",		"1"				},
	{ "block_wan_limit_icmp",	"3"				},
#ifdef TCONFIG_PROXY
	{ "multicast_pass",		"0"				},	/* enable multicast proxy */
	{ "multicast_lan",		"0"				},	/* on LAN (br0) */
	{ "multicast_quickleave",	"1"				},	/* enable quickleave mode */
	{ "multicast_custom",		""				},	/* custom config for IGMP proxy instead of default config */
	{ "udpxy_enable",		"0"				},
	{ "udpxy_lan",			"0"				},	/* listen on LAN (br0) */
	{ "udpxy_stats",		"0"				},
	{ "udpxy_clients",		"3"				},
	{ "udpxy_port",			"4022"				},
	{ "udpxy_wanface",		""				},	/* alternative wanface */
#endif /* TCONFIG_PROXY */
	{ "ne_syncookies",		"0"				},	/* tcp_syncookies */
	{ "DSCP_fix_enable",		"0"				},	/* Comacst DSCP fix */
	{ "ne_snat",			"0"				},	/* use SNAT instead of MASQUERADE */
	{ "wan_dhcp_pass",		"0"				},	/* allow DHCP responses */
	{ "fw_blackhole",		"1"				},	/* MTU black hole detection */
	{ "tcp_clamp_disable",		"0"				},	/* Adjust TCP MSS for forwarded traffic on WAN and VPN interfaces to avoid MTU-related connection issues. */

/* advanced-routing */
	{ "routes_static",		""				},
	{ "dhcpc_33",			"1"				},	/* DHCPC Static Route (option 33) */
	{ "dhcpc_121",			"1"				},	/* DHCPC Classless Static Route (option 121) */
	{ "force_igmpv2",		"0"				},
#ifdef TCONFIG_ZEBRA
	{ "dr_setting",			"0"				},	/* [ Disable | WAN | LAN | Both ] */
	{ "dr_lan_tx",			"0"				},	/* Dynamic-Routing LAN out */
	{ "dr_lan_rx",			"0"				},	/* Dynamic-Routing LAN in */
	{ "dr_wan_tx",			"0"				},	/* Dynamic-Routing WAN out */
	{ "dr_wan_rx",			"0"				},	/* Dynamic-Routing WAN in */
#endif /* TCONFIG_ZEBRA */

#ifndef TCONFIG_BCMARM
/* advanced-vlan */
	{ "trunk_vlan_so",		"0"				},	/* VLAN trunk support override */
#endif

/* advanced-wireless */
	{ "wl_txant",			"3"				},
#ifdef TCONFIG_BCMARM
	{ "wl_txpwr",			"0"				},
#else
	{ "wl_txpwr",			"42"				},
#endif
#if defined(TCONFIG_AC3200) && !defined(TCONFIG_BCM714)
	{ "wl_maxassoc",		"32"				},	/* SDK7: 32 for DHD (default); wlconf will check wireless driver maxassoc tuneable value */
	{ "wl_bss_maxassoc",		"32"				},
#else
	{ "wl_maxassoc",		"128"				},	/* Max associations driver could support (global max clients) */
	{ "wl_bss_maxassoc",		"128"				},
#endif
	{ "wl_distance",		""				},

/* forward-* */
#if defined(TCONFIG_NVRAM_32K) || defined(TCONFIG_OPTIMIZE_SIZE)
	{ "portforward",		""				},
	{ "trigforward",		""				},
#else
	{ "portforward",		"0<3<1.1.1.0/24<1000:2000<<192.168.1.2<ex: 1000 to 2000, restricted>0<2<<1000,2000<<192.168.1.2<ex: 1000 and 2000>0<1<<1000<2000<192.168.1.2<ex: different internal port>0<3<<1000:2000,3000<<192.168.1.2<ex: 1000 to 2000, and 3000>" },
	{ "trigforward",		"0<1<3000:4000<5000:6000<ex: open 5000-6000 if 3000-4000>"	},
#endif
#ifdef TCONFIG_IPV6
	{ "ipv6_portforward",		""				},
#endif
#ifdef TCONFIG_DMZ
	{ "dmz_enable",			"0"				},
	{ "dmz_ipaddr",			"0"				},
	{ "dmz_sip",			""				},
	{ "dmz_ra",			"1"				},
#endif /* TCONFIG_DMZ */

#ifdef TCONFIG_UPNP
/* forward-upnp */
	{ "upnp_enable",		"0"				},
	/* all other upnp_xyz variables, see upnp_defaults */
#endif

/* qos */
	{ "qos_enable",			"0"				},
#ifdef TCONFIG_BCMARM
	{ "qos_mode",			"1"				}, /* 1 = HTB + Leaf Qdisc, 2 = CAKE SQM */
	{ "qos_classify",		"1"				},
#ifndef TOMATO64
	{ "qos_stats",			"0"				}, /* per-connection QoS statistics */
#else
	{ "qos_stats",			"1"				}, /* per-connection QoS statistics */
#endif /* TOMATO64 */
	{ "qos_pfifo",			"3"				},	/* Set FQ_Codel Default Qdisc Scheduler */
	{ "qos_cake_prio_mode",		"0"				},
	{ "qos_cake_wash",		"0"				},
#endif
	{ "qos_ack",			"0"				},
	{ "qos_syn",			"1"				},
	{ "qos_fin",			"1"				},
	{ "qos_rst",			"1"				},
	{ "qos_udp",			"0"				},
	{ "qos_icmp",			"1"				},
	{ "qos_reset",			"1"				},
	{ "wan_qos_obw",		"700"				},
	{ "wan_qos_ibw",		"16000"				},
#ifdef TCONFIG_BCMARM
	{ "wan_qos_encap",		"0"				},
#endif
	{ "wan_qos_overhead",		"0"				},
#if defined(TCONFIG_NVRAM_32K) || defined(TCONFIG_OPTIMIZE_SIZE)
	{ "qos_orules",			"0<<-1<d<53<0<<0:10<<0<DNS"	},
#else
	{ "qos_orules",			"0<<-1<d<53<<0:10<<0<DNS>0<<-1<d<37<<0:10<<0<Time>0<<17<d<123<<0:10<<0<NTP>0<<-1<d<3455<<0:10<<0<RSVP>0<<-1<d<9<<0:50<<3<SCTP, Discard>0<<-1<x<135,2101,2103,2105<<<<3<RPC (Microsoft)>0<<17<d<3544<<<<-1<Teredo Tunnel>0<<6<x<22,2222<<<<2<SSH>0<<6<d<23,992<<<<2<Telnet>0<<6<s<80,5938,8080,2222<<<<2<Remote Access>0<<-1<x<3389<<<<2<Remote Assistance>0<<-1<x<1220,6970:7170,8554<<<<4<Quicktime/RealAudio>0<<-1<x<554,5004,5005<<<<4<RTP, RTSP>0<<-1<x<1755<<<<4<MMS (Microsoft)>0<<-1<d<3478,3479,5060:5063<<<<1<SIP, Sipgate Stun Services>0<<-1<s<53,88,3074<<<<1<Xbox Live>0<<6<d<1718:1720<<<<1<H323>0<<-1<d<4380,27000:27050,11031,11235:11335,11999,2300:2400,6073,28800:29100,47624<<<<1<Various Games>0<<-1<d<1493,1502,1503,1542,1863,1963,3389,5061,5190:5193,7001<<<<5<MSGR1 - Windows Live>0<<-1<d<1071:1074,1455,1638,1644,5000:5010,5050,5100,5101,5150,8000:8002<<<<5<MSGR2 - Yahoo>0<<-1<d<194,1720,1730:1732,5220:5223,5298,6660:6669,22555<<<<5<MSGR3 - Additional>0<<-1<d<19294:19310<<<<5<Google+ & Voice>0<<6<d<6005,6006<<<<5<Camfrog>0<<-1<x<6571,6891:6901<<<<5<WLM File/Webcam>0<<-1<x<29613<<<<5<Skype incoming>0<<6<x<4244,5242<<<<1<Viber TCP>0<<17<x<5243,9785<<<<1<Viber UDP>0<<17<x<3478:3497,16384:16387,16393:16402<<<<5<Apple Facetime/Game Center>0<<6<d<443<<0:512<<3<HTTPS>0<<6<d<443<<512:<<5<HTTPS>0<<17<d<443<<0:512<<3<QUIC>0<<17<d<443<<512:<<5<QUIC>0<<-1<a<<youtube<<<4<YouTube>0<<-1<a<<rtp<<<4<RTP>0<<-1<a<<rtmp<<<4<RTMP>0<<-1<a<<irc<<<5<IRC>0<<6<d<80,8080<<0:512<<3<HTTP, HTTP Proxy>0<<6<d<80,8080<<512:<<7<HTTP, HTTP Proxy File Transfers>0<<6<d<20,21,989,990<<<<7<FTP>0<<6<d<25,587,465,2525<<<<6<SMTP, Submission Mail>0<<6<d<110,995<<<<6<POP3 Mail>0<<6<d<119,563<<<<7<NNTP News & Downloads>0<<6<d<143,220,585,993<<<<6<IMAP Mail>0<<17<d<1:65535<<<<8<P2P (uTP, UDP)" },
#endif
	{ "qos_burst0",			""				},
	{ "qos_burst1",			""				},
	{ "qos_default",		"8"				},
	{ "qos_orates",			"5-100,5-30,5-100,5-70,5-70,5-70,5-70,5-100,5-30,1-1"				},
	{ "qos_irates",			"5-100,2-20,5-100,10-90,20-90,5-90,5-70,5-100,5-30,1-1"				},
	{ "qos_classnames",		"Service VOIP/Game Remote WWW Media HTTPS/Msgr Mail FileXfer P2P/Bulk Crawl"	},

	{ "ne_vegas",			"0"				},	/* TCP Vegas */
	{ "ne_valpha",			"2"				},
	{ "ne_vbeta",			"6"				},
	{ "ne_vgamma",			"2"				},

/* access restrictions */
	{ "rruleN",			"0"				},
#if defined(TCONFIG_NVRAM_32K) || defined(TCONFIG_OPTIMIZE_SIZE)
	{ "rrule0",			""				},
#else
	{ "rrule0",			"0|1320|300|31|||word text\n^begins-with.domain.\n.ends-with.net$\n^www.exact-domain.net$|0|example" },
#endif
	{ "rrulewp",			"80,8080"			},

/* admin-access */
	{ "http_username",		""				},	/* Username */
	{ "http_passwd",		"admin"				},	/* Password */
	{ "remote_management",		"0"				},	/* Remote Management [1|0] */
	{ "http_wanport",		"8080"				},	/* WAN port to listen on */
	{ "http_lanport",		"80"				},	/* LAN port to listen on */
	{ "http_enable",		"1"				},	/* HTTP server enable/disable */
#ifndef TOMATO64
	{ "http_lan_listeners",		"7"				},	/* Enable listeners: bit 0 = LAN1, bit 1 = LAN2, bit 2 = LAN3 */
#else
	{ "http_lan_listeners",		"127"				},	/* Enable listeners: bit 0 = LAN1, bit 1 = LAN2, bit 2 = LAN3, bit 3 = LAN4, bit 4 = LAN5, bit 5 = LAN6, bit 6 = LAN7 */
#endif /* TOMATO64 */
#ifdef TCONFIG_IPV6
	{ "http_ipv6",			"1"				},	/* Start httpd on IPv6 interfaces */
#endif
	{ "remote_upgrade",		"1"				},	/* allow remote upgrade [1|0] - for brave guys */
	{ "http_wanport_bfm",		"1"				},	/* enable/disable brute force mitigation rule for WAN port */
#ifdef TCONFIG_HTTPS
	{ "remote_mgt_https",		"0"				},	/* Remote Management use https [1|0] */
	{ "https_lanport",		"443"				},	/* LAN port to listen on */
	{ "https_enable",		"0"				},	/* HTTPS server enable/disable */
	{ "https_crt_save",		"0"				},
	{ "https_crt_cn",		""				},
	{ "https_crt_file",		""				},
	{ "https_crt_gen",		""				},
#endif
	{ "web_wl_filter",		"0"				},	/* Allow/Deny Wireless Access Web */
#ifndef TOMATO64
	{ "web_css",			"default"			},
#else
	{ "web_css",			"bluegreen2"			},
#endif /* TOMATO64 */
#ifdef TCONFIG_ADVTHEMES
	{ "web_adv_scripts",		"0"				},	/* load JS resize chart script */
#endif
	{ "web_dir",			"default"			},	/* jffs, opt, tmp or default (/www) */
	{ "ttb_css",			"example"			},	/* Tomato Themes Base - default theme name */
#ifdef TCONFIG_USB
	{ "ttb_loc",			""				},	/* Tomato Themes Base - default files location */
	{ "ttb_url",			"http://ttb.mooo.com http://ttb.ath.cx http://ttb.ddnsfree.com"},	/* Tomato Themes Base - default URL */
#endif
	{ "web_svg",			"1"				},
	{ "telnetd_eas",		"0"				},
	{ "telnetd_port",		"23"				},
	{ "sshd_eas",			"1"				},	/* enable sshd by default */
	{ "sshd_pass",			"1"				},
	{ "sshd_port",			"22"				},
	{ "sshd_remote",		"0"				},
	{ "sshd_motd",			"1"				},
	{ "sshd_rport",			"22"				},
	{ "sshd_authkeys",		""				},
	{ "sshd_hostkey",		""				},
	{ "sshd_dsskey",		""				},
	{ "sshd_ecdsakey",		""				},
	{ "sshd_forwarding",		"1"				},
	{ "rmgt_sip",			""				},	/* remote management: source ip address */
	{ "ne_shlimit",			"1,3,60"			},	/* enable limit connection attempts for sshd */
	{ "ipsec_pass",			"1"				},	/* Enable IPSec Passthrough 0=Disabled, 1=IPv4 + IPv6, 2=IPv6 only, 3=IPv4 only */

	{ "http_id",			""				},
	{ "web_mx",			"status,bwm"			},
	{ "web_pb",			""				},

/* admin-bwm */
	{ "rstats_enable",		"1"				},
	/* all other rstats_xyz variables, see rstats_defaults */

/* admin-ipt */
	{ "cstats_enable",		"0"				},
	/* all other cstats_xyz variables, see cstats_defaults */

/* advanced-buttons */
#ifdef TCONFIG_BCMARM
	{ "stealth_mode",		"0"				},
	{ "stealth_iled",		"0"				},
	{ "blink_wl",			"1"				},	/* enable blink by default (for wifi) */
	{ "sesx_led",			"12"				},	/* enable LEDs at startup: bit 0 = LED_AMBER, bit 1 = LED_WHITE, bit 2 = LED_AOSS, bit 3 = LED_BRIDGE; Default: LED_AOSS + LED_Bridge turned On */
#else
	{ "sesx_led",			"0"				},
#endif
	{ "sesx_b0",			"1"				},
	{ "sesx_b1",			"4"				},
	{ "sesx_b2",			"4"				},
	{ "sesx_b3",			"4"				},
	{ "sesx_script",
		"[ $1 -ge 20 ] && telnetd -p 233 -l /bin/sh\n"
	},
#ifndef TCONFIG_BCMARM
#if defined(TCONFIG_NVRAM_32K) || defined(TCONFIG_OPTIMIZE_SIZE)
	{ "script_brau",		""				},
#else
	{ "script_brau",
		"if [ ! -e /tmp/switch-start ]; then\n"
		"  # do something at startup\n"
		"  echo position at startup was $1 >/tmp/switch-start\n"
		"  exit\n"
		"fi\n"
		"if [ $1 = \"bridge\" ]; then\n"
		"  # do something\n"
		"  led bridge on\n"
		"elif [ $1 = \"auto\" ]; then\n"
		"  # do something\n"
		"  led bridge off\n"
		"fi\n"
	},
#endif
#endif /* !TCONFIG_BCMARM */

/* admin-log */
	{ "log_remote",			"0"				},
	{ "log_remoteip",		""				},
	{ "log_remoteport",		"514"				},
	{ "log_file",			"1"				},
	{ "log_file_custom",		"0"				},
	{ "log_file_path",		"/var/log/messages"		},
	{ "log_file_size",		"50"				},
	{ "log_file_keep",		"1"				},
	{ "log_limit",			"60"				},
	{ "log_in",			"0"				},
	{ "log_out",			"0"				},
	{ "log_mark",			"60"				},
	{ "log_events",			""				},
	{ "log_dropdups",		"0"				},
	{ "log_min_level",		"8"				},

/* admin-log-webmonitor */
	{ "log_wm",			"0"				},
	{ "log_wmtype",			"0"				},
	{ "log_wmip",			""				},
	{ "log_wmdmax",			"2000"				},
	{ "log_wmsmax",			"2000"				},
	{ "webmon_bkp",			"0"				},
	{ "webmon_dir",			"/tmp"				},
	{ "webmon_shrink",		"0"				},

/* admin-debugging */
	{ "debug_nocommit",		"0"				},
	{ "debug_cprintf",		"0"				},
	{ "debug_cprintf_file",		"0"				},
	{ "debug_logsegfault",		"0"				},
	{ "console_loglevel",		"1"				},
#ifndef TOMATO64
	{ "t_cafree",			"1"				},
#else
	{ "t_cafree",			"0"				},
#endif /* TOMATO64 */
	{ "t_hidelr",			"0"				},
	{ "debug_ddns",			"0"				},
#ifdef TCONFIG_BCM714
	{ "debug_wlx_shdown",		"0"				},	/* Shutdown wl radio eth1 (bit 0) and/or eth2 (bit 1) and/or eth3 (bit 2) */
#endif /* TCONFIG_BCM714 */
	{ "http_nocache",		"0"				},

/* admin-cifs */
	{ "cifs1",			""				},
	{ "cifs2",			""				},

/* admin-jffs2 */
	{ "jffs2_on",			"0"				},
	{ "jffs2_exec",			""				},
	{ "jffs2_auto_unmount",		"0"				},	/* automatically unmount JFFS2 during FW upgrade */

/* admin-tomatoanon */
	{ "tomatoanon_enable",		"0"				},
	{ "tomatoanon_notify",		"1"				},
	{ "tomatoanon_id",		""				},

#ifdef TCONFIG_USB
/* nas-usb */
	{ "usb_enable",			"1"				},
#ifndef TOMATO64
	{ "usb_uhci",			"0"				},
	{ "usb_ohci",			"0"				},
#else
	{ "usb_uhci",			"-1"				},
	{ "usb_ohci",			"1"				},
#endif /* TOMATO64 */
	{ "usb_usb2",			"1"				},
#ifdef TCONFIG_BCMARM
#ifndef TOMATO64
	{ "usb_usb3",			"0"				},
#else
	{ "usb_usb3",			"1"				},
#endif /* TOMATO64 */
#endif
#ifdef TCONFIG_MICROSD
	{ "usb_mmc",			"-1"				},
#endif
	{ "usb_irq_thresh",		"0"				},
	{ "usb_storage",		"1"				},
	{ "usb_printer",		"0"				},
	{ "usb_printer_bidirect",	"0"				},
	{ "usb_ext_opt",		""				},
	{ "usb_fat_opt",		""				},
	{ "usb_ntfs_opt",		""				},
#ifdef TCONFIG_BCMARM
#ifndef TOMATO64
	{ "usb_fs_exfat",		"0"				},
#else
	{ "usb_fs_exfat",		"1"				},
#endif /* TOMATO64 */
	{ "usb_fs_ext4",		"1"				},
#else
	{ "usb_fs_ext3",		"1"				},
#endif
	{ "usb_fs_fat",			"1"				},
#ifdef TCONFIG_NTFS
	{ "usb_fs_ntfs",		"1"				},
#ifdef TCONFIG_BCMARM
#ifdef TCONFIG_TUXERA
	{ "usb_ntfs_driver",		"tuxera"			},
#elif defined(TCONFIG_UFSD)
	{ "usb_ntfs_driver",		"paragon"			},
#else
	{ "usb_ntfs_driver",		"ntfs3g"			},
#endif
#endif /* TCONFIG_BCMARM */
#endif /* TCONFIG_NTFS */
#ifdef TCONFIG_HFS
#ifndef TOMATO64
	{ "usb_fs_hfs",			"0"				},
#else
	{ "usb_fs_hfs",			"1"				},
#endif /* TOMATO64 */
#ifdef TCONFIG_BCMARM
#ifdef TCONFIG_TUX_HFS
	{ "usb_hfs_driver",		"tuxera"			},
#else
	{ "usb_hfs_driver",		"kernel"			},
#endif
#endif /* TCONFIG_BCMARM */
#endif /* TCONFIG_HFS */
#ifdef TCONFIG_ZFS
	{ "usb_fs_zfs",			"0"				},
	{ "usb_fs_zfs_automount",	"1"				},
	{ "zfs_mount_script",		""				},
#endif
#ifdef TCONFIG_UPS
	{ "usb_apcupsd",		"0"				},
	{ "usb_apcupsd_custom",		"0"				},	/* 1 - use custom config file /etc/apcupsd.conf */
#endif
	{ "usb_automount",		"1"				},
#if 0
	{ "usb_bdflush",		"30 500 0 0 100 100 60 0 0"	},
#endif
	{ "script_usbhotplug",		""				},
	{ "script_usbmount",		""				},
	{ "script_usbumount",		""				},
	{ "idle_enable",		"0"				},
#endif /* TCONFIG_USB */

#ifdef TCONFIG_FTP
/* nas-ftp */
	{ "ftp_enable",			"0"				},
	/* all other ftp_xyz variables, see ftp_defaults */
#endif /* TCONFIG_FTP */

#ifdef TCONFIG_SNMP
	{ "snmp_enable",		"0"				},
	/* all other snmp_xyz variables, see snmp_defaults */
#endif /* TCONFIG_SNMP */

#ifdef TCONFIG_SAMBASRV
/* nas-samba */
	{ "smbd_enable",		"0"				},
	{ "smbd_wgroup",		"WORKGROUP"			},
	{ "smbd_master",		"1"				},
	{ "smbd_wins",			"1"				},
	{ "smbd_cpage",			""				},
	{ "smbd_cset",			"utf8"				},
	{ "smbd_custom",		""				},
	{ "smbd_autoshare",		"2"				},
	{ "smbd_shares",		"jffs</jffs<JFFS<1<0>root$</<Hidden Root<0<1"	},
	{ "smbd_user",			"nas"				},
	{ "smbd_passwd",		""				},
	{ "smbd_ifnames",		"br0"				},
#ifndef TOMATO64
	{ "smbd_protocol",		"2"				},	/* 0 - SMB1, 1 - SMB2, 2 - SMB1+SMB2 (default) */
#else /* TOMATO64 */
	{ "smbd_protocol",		"4"				},	/* 0 - SMB1, 1 - SMB2, 2 - SMB1+SMB2, 3 - SMB3, 4 - SMB2+SMB3 (default), 5 - SMB1+SMB2+SMB3 */
#endif /* TOMATO64 */
#ifdef TCONFIG_GROCTRL
	{ "gro_disable",		"1"				},	/* GRO enalbe - 0 ; disable - 1 (default) */
#endif
#endif /* TCONFIG_SAMBASRV */

#ifdef TCONFIG_MEDIA_SERVER
/* nas-media */
	{ "ms_enable",			"0"				},	/* 0:Disable 1:Enable 2:Enable&Rescan */
	{ "ms_dirs",			"/mnt<"				},
	{ "ms_port",			"0"				},
	{ "ms_dbdir",			""				},
	{ "ms_ifname",			"br0"				},
	{ "ms_tivo",			"0"				},
	{ "ms_stdlna",			"0"				},
	{ "ms_sas",			"0"				},
	{ "ms_autoscan",		"1"				},
	{ "ms_custom",			""				},
#endif /* TCONFIG_MEDIA_SERVER */

#ifdef TCONFIG_SDHC
/* admin-sdhc */
	{ "mmc_on",			"0"				},
	{ "mmc_cs",			"7"				},
	{ "mmc_clk",			"3"				},
	{ "mmc_din",			"2"				},
	{ "mmc_dout",			"4"				},
	{ "mmc_fs_partition",		"1"				},
	{ "mmc_fs_type",		"ext2"				},
	{ "mmc_exec_mount",		""				},
	{ "mmc_exec_umount",		""				},
#endif

/* admin-sch */
	{ "sch_rboot",			""				},
	{ "sch_rcon",			""				},
	{ "sch_c1",			""				},
	{ "sch_c2",			""				},
	{ "sch_c3",			""				},
	{ "sch_c4",			""				},
	{ "sch_c5",			""				},
	{ "sch_c1_cmd",			""				},
	{ "sch_c2_cmd",			""				},
	{ "sch_c3_cmd",			""				},
	{ "sch_c4_cmd",			""				},
	{ "sch_c5_cmd",			""				},

/* admin-script */
	{ "script_init",		""				},
	{ "script_shut",		""				},
	{ "script_fire",		""				},
	{ "script_wanup",		""				},
	{ "script_mwanup",		""				},

#ifdef TCONFIG_NFS
	{ "nfs_enable",			"0"				},
	{ "nfs_enable_v2",		"0"				},
	{ "nfs_exports",		""				},
#endif /* TCONFIG_NFS */

#ifdef TCONFIG_OPENVPN
/* vpn */
	{ "vpns_eas",			""				},
	{ "vpns_dns",			""				},
	{ "vpnc_eas",			""				},
#endif /* TCONFIG_OPENVPN */

#ifdef TCONFIG_PPTPD
	{ "pptpc_eas",			"0"				},
	{ "pptpc_usewan",		"none"				},
	{ "pptpc_peerdns",		"0"				},
	{ "pptpc_mtuenable",		"0"				},
	{ "pptpc_mtu",			"1400"				},
	{ "pptpc_mruenable",		"0"				},
	{ "pptpc_mru",			"1400"				},
	{ "pptpc_nat",			"0"				},
	{ "pptpc_srvip",		""				},
	{ "pptpc_srvsub",		"10.0.0.0"			},
	{ "pptpc_srvsubmsk",		"255.0.0.0"			},
	{ "pptpc_username",		""				},
	{ "pptpc_passwd",		""				},
	{ "pptpc_crypt",		"0"				},
	{ "pptpc_custom",		""				},
	{ "pptpc_dfltroute",		"0"				},
	{ "pptpc_stateless",		"1"				},
	{ "pptpd_chap",			"0"				},	/* 0/1/2 (Auto/MS-CHAPv1/MS-CHAPv2) */
#endif /* TCONFIG_PPTPD */

#ifdef TCONFIG_TINC
	{"tinc_enable",			"0"				},
	{"tinc_name",			""				},
	{"tinc_devicetype",		"tun"				},	/* tun, tap */
	{"tinc_mode",			"switch"			},	/* switch, hub */
	{"tinc_vpn_netmask",		"255.255.0.0"			},
	{"tinc_private_rsa",		""				},
	{"tinc_private_ed25519",	""				},
	{"tinc_custom",			""				},
	{"tinc_hosts",			""				},
	{"tinc_manual_firewall",	""				},
	{"tinc_manual_tinc_up",		"0"				},
	{"tinc_poll",			"0"				},
	/* scripts */
	{"tinc_tinc_up",		""				},
	{"tinc_tinc_down",		""				},
	{"tinc_host_up",		""				},
	{"tinc_host_down",		""				},
	{"tinc_subnet_up",		""				},
	{"tinc_subnet_down",		""				},
	{"tinc_firewall",		""				},
#endif /* TCONFIG_TINC */

#ifdef TCONFIG_WIREGUARD
	{"wg_adns",			""				},
#endif /* TCONFIG_WIREGUARD */

#ifdef TCONFIG_BT
/* nas-transmission */
	{ "bt_enable",			"0"				},
#ifdef TCONFIG_BBT
	{ "bt_binary",			"internal"			},
#else
	{ "bt_binary",			"optware"			},
#endif /* TCONFIG_BBT */
	{ "bt_binary_custom",		"/path/to/binaries/directory"	},
	{ "bt_custom",			""				},
	{ "bt_port",			"51515"				},
	{ "bt_dir",			"/mnt"				},
	{ "bt_incomplete",		"1"				},
	{ "bt_autoadd",			"1"				},
	{ "bt_settings",		"down_dir"			},
	{ "bt_settings_custom",		"/etc/transmission"		},
	{ "bt_rpc_enable",		"1"				},
	{ "bt_rpc_wan",			"0"				},
	{ "bt_auth",			"1"				},
	{ "bt_login",			"admin"				},
	{ "bt_password",		"admin11"			},
	{ "bt_port_gui",		"9091"				},
	{ "bt_dl_enable",		"0"				},
	{ "bt_ul_enable",		"0"				},
	{ "bt_dl",			"248"				},
	{ "bt_ul",			"64"				},
	{ "bt_peer_limit_global",	"150"				},
	{ "bt_peer_limit_per_torrent",	"30"				},
	{ "bt_ul_slot_per_torrent",	"10"				},
	{ "bt_ratio_enable",		"0"				},
	{ "bt_ratio",			"1.0000"			},
	{ "bt_ratio_idle_enable",	"0"				},
	{ "bt_ratio_idle",		"30"				},
	{ "bt_dht",			"0"				},
	{ "bt_pex",			"0"				},
	{ "bt_lpd",			"0"				},
	{ "bt_utp",			"1"				},
	{ "bt_blocklist",		"0"				},
	{ "bt_blocklist_url",		"http://list.iblocklist.com/?list=bt_level1"	},
	{ "bt_sleep",			"10"				},
	{ "bt_check_time",		"15"				},
	{ "bt_dl_queue_enable",		"0"				},
	{ "bt_dl_queue_size",		"5"				},
	{ "bt_ul_queue_enable",		"0"				},
	{ "bt_ul_queue_size",		"5"				},
	{ "bt_message",			"2"				},
	{ "bt_log",			"0"				},
	{ "bt_log_path",		"/var/log"			},
#endif /* TCONFIG_BT */

/* bwlimit */
	{ "bwl_enable",			"0"				},
	{ "bwl_rules",			""				},
	{ "bwl_lan_enable",		"0"				},
	{ "bwl_lan_dlc",		""				},
	{ "bwl_lan_ulc",		""				},
	{ "bwl_lan_dlr",		""				},
	{ "bwl_lan_ulr",		""				},
	{ "bwl_lan_tcp",		"0"				},	/* unlimited */
	{ "bwl_lan_udp",		"0"				},	/* unlimited */
	{ "bwl_lan_prio",		"3"				},

#ifdef TOMATO64
/* bandwidth quotas (xt_bandwidth) */
	{ "quota_enable",		"0"				},
	{ "quota_rules",		""				},
	{ "quota_nextid",		"1"				},
	{ "quota_path",			""				},
	{ "quota_stime",		"4"				},	/* save interval, hours */
#endif /* TOMATO64 */

#ifdef TCONFIG_NOCAT
	{ "NC_enable",			"0"				},	/* enable NoCatSplash */
	{ "NC_Verbosity",		"2"				},
	{ "NC_GatewayName",		"Tomato64 Captive Portal"	},
	{ "NC_GatewayPort",		"5280"				},
	{ "NC_GatewayMode",		"Open"				},
	{ "NC_DocumentRoot",		"/tmp/splashd"			},
	{ "NC_ExcludePorts",		"1863"				},
	{ "NC_HomePage",		"https://startpage.com"		},
	{ "NC_ForcedRedirect",		"0"				},
	{ "NC_IdleTimeout",		"0"				},
	{ "NC_MaxMissedARP",		"5"				},
	{ "NC_PeerChecktimeout",	"0"				},
	{ "NC_LoginTimeout",		"3600"				},
	{ "NC_RenewTimeout",		"0"				},
	{ "NC_AllowedWebHosts",		""				},
	{ "NC_BridgeLAN",		"br0"				},
#endif /* TCONFIG_NOCAT */

#ifdef TCONFIG_NGINX
	{ "nginx_enable",		"0"				},	/* NGinX enabled */
	{ "nginx_php",			"0"				},	/* PHP enabled */
	{ "nginx_keepconf",		"0"				},	/* Enable/disable keep configuration files unmodified in /etc/nginx */
	{ "nginx_docroot",		"/www"				},	/* path for server files */
	{ "nginx_port",			"85"				},	/* port to listen */
	{ "nginx_remote",		"0"				},	/* open port from WAN side */
	{ "nginx_fqdn",			"Tomato64"			},	/* server name */
	{ "nginx_upload",		"100"				},	/* upload file size limit */
	{ "nginx_priority",		"10"				},	/* server priority = worker_priority */
	{ "nginx_custom",		""				},	/* additional lines for nginx.conf */
	{ "nginx_httpcustom",		""				},	/* additional lines for nginx.conf */
	{ "nginx_servercustom",		""				},	/* additional lines for nginx.conf */
	{ "nginx_phpconf",		""				},	/* additional lines for php.ini */
#ifdef TCONFIG_BCMARM
	{ "nginx_phpfpmconf",		""				},	/* additional lines for php-fpm.conf */
#endif
	{ "nginx_user",			"root"				},	/* user/group */
	{ "nginx_override",		"0"				},	/* use user config */
	{ "nginx_overridefile",		"/path/to/nginx.conf"		},	/* path/to/user/nginx.conf */
	{ "nginx_h5aisupport",		"0"				},	/* enable h5ai support */
	{ "nginx_sleep",		"1"				},	/* delay at startup */

	{ "mysql_enable",		"0"				},
	{ "mysql_sleep",		"2"				},
	{ "mysql_check_time",		"5"				},
	{ "mysql_binary",		"internal"			},
	{ "mysql_binary_custom",	"/mnt/sda1/mysql/bin"		},
#ifndef TOMATO64
	{ "mysql_usb_enable",		"1"				},
#else
	{ "mysql_usb_enable",		"0"				},
#endif /* TOMATO64 */
	{ "mysql_dlroot",		""				},
#ifndef TOMATO64
	{ "mysql_datadir",		"data"				},
	{ "mysql_tmpdir",		"tmp"				},
#else
	{ "mysql_datadir",		"/mysql/data"			},
	{ "mysql_tmpdir",		"/mysql/tmp"			},
#endif /* TOMATO64 */
	{ "mysql_server_custom",	""				},
	{ "mysql_port",			"3306"				},
	{ "mysql_allow_anyhost",	"0"				},
	{ "mysql_init_rootpass",	"0"				},
	{ "mysql_username",		"root"				},	/* mysqladmin username */
	{ "mysql_passwd",		"admin"				},	/* mysqladmin password */
	{ "mysql_key_buffer",		"16"				},	/* KB */
	{ "mysql_max_allowed_packet",	"4"				},	/* MB */
	{ "mysql_thread_stack",		"128"				},	/* KB */
	{ "mysql_thread_cache_size",	"8"				},
	{ "mysql_init_priv",		"0"				},
	{ "mysql_table_open_cache",	"4"				},
	{ "mysql_sort_buffer_size",	"128"				},	/* KB */
	{ "mysql_read_buffer_size",	"128"				},	/* KB */
	{ "mysql_query_cache_size",	"16"				},	/* MB */
	{ "mysql_read_rnd_buffer_size",	"256"				},	/* KB */
	{ "mysql_net_buffer_length",	"2"				},	/* K */
	{ "mysql_max_connections",	"100"				},
#endif /* TCONFIG_NGINX */

#ifdef TCONFIG_TOR
	{ "tor_enable",			"0"				},
	{ "tor_solve_only",		"0"				},
	{ "tor_socksport",		"9050"				},
	{ "tor_transport",		"9040"				},
	{ "tor_dnsport",		"9053"				},
	{ "tor_ctrlport",		"9051"				},
	{ "tor_datadir",		"/tmp/tor"			},
	{ "tor_iface",			"br0"				},
	{ "tor_users",			"192.168.1.0/24"		},
	{ "tor_custom",			""				},
	{ "tor_ports",			"80"				},
	{ "tor_ports_custom",		"80,443,8080:8880"		},
#endif /* TCONFIG_TOR */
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
	{ "set_macs",			"0"				},
	{ "fs_expanded",		"0"				},
	{ "fs_mount_ro",		"0"				},

#ifndef TOMATO64_BE14000
	{ "wan_ifnameX",		"eth0"				},
#else
	{ "wan_ifnameX",		"eth1"				},
#endif /* TOMATO64_BE14000 */
	{ "wan_ifnameX_vlan",		"vlan0"				},

	{ "lan_ifname",			"br0"				},
#if defined(TOMATO64_X86_64) || defined(TOMATO64_ARMSR)
	{ "lan_ifnames",		"eth1 eth2 eth3 eth4 eth5 eth6 eth7 eth8"	},
#endif /* TOMATO64_X86_64 || TOMATO64_ARMSR */
#ifdef TOMATO64_MT6000
	{ "lan_ifnames",		"eth1 eth2 eth3 eth4 eth5"	},
#endif /* TOMATO64_MT6000 */
#ifdef TOMATO64_MT3600BE
	{ "lan_ifnames",		"eth1"				},
#endif /* TOMATO64_MT3600BE */
#ifdef TOMATO64_BE12PRO
	{ "lan_ifnames",		"eth1 eth2 eth3 eth4"		},
#endif /* TOMATO64_BE12PRO */
#ifdef TOMATO64_BE14000
	{ "lan_ifnames",		"eth0 eth2 eth3 eth4 eth5 eth6 eth7 eth8 eth9"	},
#endif /* TOMATO64_BE14000 */
#ifdef TOMATO64_BPIR3
	{ "lan_ifnames",		"eth1 eth2 eth3 eth4 eth5 eth6"	},
#endif /* TOMATO64_BPIR3 */
#ifdef TOMATO64_BPIR3MINI
	{ "lan_ifnames",		"eth1"				},
#endif /* TOMATO64_BPIR3MINI */
#ifdef TOMATO64_RPI4
	{ "lan_ifnames",		"eth1 eth2 eth3 eth4"				},
#endif /* TOMATO64_RPI4 */
#ifdef TOMATO64_R6S
	{ "lan_ifnames",		"eth1 eth2"			},
#endif /* TOMATO64_R6S */
#ifdef TOMATO64_R5S
	{ "lan_ifnames",		"eth1 eth2"			},
#endif /* TOMATO64_R5S */
#ifdef TOMATO64_R76S
	{ "lan_ifnames",		"eth1"				},
#endif /* TOMATO64_R76S */
#ifdef TOMATO64_BCM53XX
	{ "lan_ifnames",		"eth1 eth2 eth3 eth4 wl0 wl1"	},
	{ "wl_ifnames",			"wl0 wl1"			},
	{ "wl0_ifname",			"wl0"				},
	{ "wl1_ifname",			"wl1"				},
	{ "wl0_nband",			"2"				},	/* 2.4 GHz */
	{ "bcm53xx_wifi",		"wl"				},	/* driver for the built-in radios: wl (wl.ko) or b43 (b43-next); needs reboot */
#endif /* TOMATO64_BCM53XX */
	{ "lan_ifnames_vlan",		"vlan1"				},

	{ "boardflags",			"0x0100"			},
#ifndef TOMATO64_BE14000
	{ "vlan0ports",			"0 9"				},
#else
	{ "vlan0ports",			"1 10"				},	/* WAN = eth1, CPU = 10 */
#endif /* TOMATO64_BE14000 */
#if defined(TOMATO64_X86_64) || defined(TOMATO64_ARMSR)
	{ "vlan1ports",			"1 2 3 4 5 6 7 8 9*"		},
#endif /* TOMATO64_X86_64 || TOMATO64_ARMSR */
#ifdef TOMATO64_MT6000
	{ "vlan1ports",			"1 2 3 4 5 9*"			},
#endif /* TOMATO64_MT6000 */
#ifdef TOMATO64_MT3600BE
	{ "vlan1ports",			"1 9*"				},
#endif /* TOMATO64_MT3600BE */
#ifdef TOMATO64_BE12PRO
	{ "vlan1ports",			"1 2 3 4 9*"			},
#endif /* TOMATO64_BE12PRO */
#ifdef TOMATO64_BE14000
	{ "vlan1ports",			"0 2 3 4 5 6 7 8 9 10*"		},
#endif /* TOMATO64_BE14000 */
#ifdef TOMATO64_BPIR3
	{ "vlan1ports",			"1 2 3 4 5 6 9*"		},
#endif /* TOMATO64_BPIR3 */
#ifdef TOMATO64_BPIR3MINI
	{ "vlan1ports",			"1 9*"				},
#endif /* TOMATO64_BPIR3MINI */
#ifdef TOMATO64_RPI4
	{ "vlan1ports",			"1 2 3 4 9*"				},
#endif /* TOMATO64_RPI4 */
#ifdef TOMATO64_R6S
	{ "vlan1ports",			"1 2 9*"			},
#endif /* TOMATO64_R6S */
#ifdef TOMATO64_R5S
	{ "vlan1ports",			"1 2 9*"			},
#endif /* TOMATO64_R5S */
#ifdef TOMATO64_R76S
	{ "vlan1ports",			"1 9*"				},
#endif /* TOMATO64_R76S */
#ifdef TOMATO64_BCM53XX
	{ "vlan1ports",			"1 2 3 4 9*"			},
#endif /* TOMATO64_BCM53XX */
#ifdef TOMATO64_BE14000
	/* Front panel. The UI reads these instead of the UCI file it uses
	   upstream: /etc is a tmpfs here, so a config file would have to be
	   seeded every boot and would still be invisible to the web GUI. Each
	   one is panel_<option>, where <option> is the name the UI's pages ask
	   for. */
	{ "panel_pages",		"menu traffic weather wifi wifitoggles radio qrcodes clients interfaces ports vpn system brightness reboot" },
	{ "panel_auto_lock",		"5"				},	/* minutes of no touch before the clock, 1-30, or 0 for never */
	{ "panel_idle_mode",		"on"				},	/* on leaves the clock lit, blank turns the backlight off */
	{ "panel_brightness",		"100"				},	/* 10-100; the brightness page writes it back */
	{ "panel_background",		"7"				},	/* 1-8 gradients, 0 for black */
	{ "panel_list_opacity",		"85"				},	/* 0-100, how solid a list card is */
	{ "panel_clock_24h",		"1"				},
	{ "panel_temp_unit",		"c"				},	/* c or f, for the SoC temperature and the weather */
	{ "panel_scroll",		"1"				},	/* 1 the page follows the finger, 0 it changes in one step */
	{ "panel_test_pages",		"0"				},
	{ "panel_pin",			""				},	/* six digits to lock the panel, empty for none */
	{ "panel_latitude",		""				},	/* both needed, or the weather page is left out */
	{ "panel_longitude",		""				},
#endif /* TOMATO64_BE14000 */
#ifdef TOMATO64_WIFI
	{"wifi_sta_list",		""				},
	{"wifi_phy_count",		"0"				},	/* Detected PHY count (cleared on boot) */

	/* Expected PHY count - device-specific constant */
#if defined(TOMATO64_MT6000)
	{"wifi_phy_count_expected",	"2"				},	/* MT6000: 2.4GHz + 5GHz */
#elif defined(TOMATO64_MT3600BE)
	{"wifi_phy_count_expected",	"2"				},	/* MT3600BE: MT7990 2.4GHz + 5GHz */
#elif defined(TOMATO64_BE12PRO)
	{"wifi_phy_count_expected",	"2"				},	/* BE12 Pro: MT7992 2.4GHz + 5GHz */
#elif defined(TOMATO64_BE14000)
	{"wifi_phy_count_expected",	"3"				},	/* BE14000: MT7996 2.4GHz + 5GHz + 6GHz */
#elif defined(TOMATO64_BPIR3)
	{"wifi_phy_count_expected",	"2"				},	/* BPI-R3: 2.4GHz + 5GHz */
#elif defined(TOMATO64_BPIR3MINI)
	{"wifi_phy_count_expected",	"2"				},	/* BPI-R3 Mini: 2.4GHz + 5GHz */
#elif defined(TOMATO64_RPI4)
	{"wifi_phy_count_expected",	"1"				},	/* RPI4: single dual-band PHY (2.4GHz + 5GHz) */
#elif defined(TOMATO64_R6S)
	{"wifi_phy_count_expected",	"0"				},	/* R6S: no built-in WiFi */
#elif defined(TOMATO64_R5S)
	{"wifi_phy_count_expected",	"0"				},	/* R5S: no built-in WiFi */
#elif defined(TOMATO64_R76S)
	{"wifi_phy_count_expected",	"0"				},	/* R76S: optional RTL8822CS WiFi module (not expected by default) */
#elif defined(TOMATO64_BCM53XX)
	{"wifi_phy_count_expected",	"0"				},	/* BCM53XX: none with wl; bcm53xx_load_b43() sets it at boot */
#elif defined(TOMATO64_X86_64)
	{"wifi_phy_count_expected",	"0"				},	/* x86_64: optional WiFi (add-in cards) */
#elif defined(TOMATO64_ARMSR)
	{"wifi_phy_count_expected",	"0"				},	/* armsr: ARM64 SystemReady, optional USB WiFi */
#else
	{"wifi_phy_count_expected",	"0"				},	/* Unknown device: no wifi by default */
#endif

	/* PHY0: 2.4GHz band */
#ifndef TOMATO64_BCM53XX
	WIFI_DEF_PHY_BLOCK(0, "2g", WIFI_DEFAULT_MODE, "auto", "20")
#else
	WIFI_DEF_PHY_BLOCK(0, "2g", "n", "6", "20")
#endif /* TOMATO64_BCM53XX */

	/* phy0iface0: special defaults (enabled on certain devices, Tomato64 SSID set) */
#if defined(TOMATO64_MT6000) || defined(TOMATO64_MT3600BE) || defined(TOMATO64_BE12PRO) || defined(TOMATO64_BE14000) || defined(TOMATO64_BPIR3) || defined(TOMATO64_BPIR3MINI) || defined(TOMATO64_BCM53XX)
	{"wifi_phy0iface0_enable",	"1"				},
#else
	{"wifi_phy0iface0_enable",	"0"				},
#endif
	{"wifi_phy0iface0_mode",	"ap"				},
	{"wifi_phy0iface0_essid",	"Tomato64"			},
	{"wifi_phy0iface0_bssid",	""				},
	{"wifi_phy0iface0_network",	"br0"				},
	{"wifi_phy0iface0_hidden",	""				},
	{"wifi_phy0iface0_wmm",		"1"				},
	{"wifi_phy0iface0_uapsd",	"1"				},
	{"wifi_phy0iface0_encryption",	"psk2"				},
	{"wifi_phy0iface0_cipher",	"auto"				},
	{"wifi_phy0iface0_key",		"glmt6000"			},
	{"wifi_phy0iface0_isolate",	""				},
	{"wifi_phy0iface0_br_isolate",	""				},
	{"wifi_phy0iface0_ifname",	""				},
	{"wifi_phy0iface0_macfilter",	""				},
	{"wifi_phy0iface0_maclist",	""				},
	{"wifi_phy0iface0_custom",	""				},
	{"wifi_phy0iface0_mesh_fwding",	"1"				},
	{"wifi_phy0iface0_mesh_rssi_threshold", "0"			},
	{"wifi_phy0iface0_ieee80211r",			"0"		},
	{"wifi_phy0iface0_nasid",			""		},
	{"wifi_phy0iface0_mobility_domain",		""		},
	{"wifi_phy0iface0_reassociation_deadline",	""		},
	{"wifi_phy0iface0_ft_over_ds",			"0"		},
	{"wifi_phy0iface0_ft_psk_generate_local",	"1"		},
	{"wifi_phy0iface0_r0_key_lifetime",		""		},
	{"wifi_phy0iface0_r1_key_holder",		""		},
	{"wifi_phy0iface0_pmk_r1_push",			"0"		},
	{"wifi_phy0iface0_r0kh",			""		},
	{"wifi_phy0iface0_r1kh",			""		},
	{"wifi_phy0iface0_ieee80211k",			"0"		},
	{"wifi_phy0iface0_rrm_neighbor_report",		"1"		},
	{"wifi_phy0iface0_rrm_beacon_report",		"1"		},
	{"wifi_phy0iface0_time_advertisement",		"0"		},
	{"wifi_phy0iface0_time_zone",			""		},
	{"wifi_phy0iface0_wnm_sleep_mode",		"0"		},
	{"wifi_phy0iface0_wnm_sleep_mode_no_keys",	"0"		},
	{"wifi_phy0iface0_bss_transition",		"0"		},
	{"wifi_phy0iface0_proxy_arp",			"0"		},
	{"wifi_phy0iface0_mlo",				"0"		},
	{"wifi_phy0iface0_mlo_links",			""		},

	/* phy0 ifaces 1-15: generic disabled defaults */
	WIFI_DEF_PHY0_IFACES_1_15

	/* PHY1: 5GHz band, all 16 ifaces generic */
#if WIFI_PHY_COUNT >= 2
#ifndef TOMATO64_BCM53XX
	WIFI_DEF_PHY_BLOCK(1, "5g", WIFI_DEFAULT_MODE, "auto", "80")
#else
	WIFI_DEF_PHY_BLOCK(1, "5g", "ac", "36", "80")
#endif /* TOMATO64_BCM53XX */
	WIFI_DEF_PHY_IFACES(1)
#endif

	/* PHY2: 5GHz band, all 16 ifaces generic (6GHz on tri-band MT7996) */
#if WIFI_PHY_COUNT >= 3
#ifndef TOMATO64_BE14000
	WIFI_DEF_PHY_BLOCK(2, "5g", WIFI_DEFAULT_MODE, "auto", "80")
#else
	WIFI_DEF_PHY_BLOCK(2, "6g", WIFI_DEFAULT_MODE, "auto", "160")
#endif /* TOMATO64_BE14000 */
	WIFI_DEF_PHY_IFACES(2)
#endif
	{"wifi_vht_2g",			"0"			},	/* mt76: non-standard VHT (256-QAM) rates on 2.4 GHz; module param, needs reboot */
#endif /* TOMATO64_WIFI */

	{ "ctf_disable",		"1"				},
	{ "flow_offloading",		"0"				},
	{ "wed_offloading",		"0"				},
	{ "bridger_enable",		"0"				},	/* bridge forwarding accelerator (bridger): 0 = off, 1 = on */
#ifdef TOMATO64_HAS_MT7996APP
	{ "mt7996app_enable",		"0"				},	/* Tools > Wireless Monitor: run the mt7996app dashboard daemon */
	{ "mt7996app_history",		""				},	/* file to keep its traffic history in across restarts; empty = RAM only */
#endif /* TOMATO64_HAS_MT7996APP */
	{ "packet_steering",		"1"				},	/* enabled, same as OpenWrt's default */
	{ "steering_flows",		"0"				},
	{ "steering_flows_custom",	"0"				},
#ifdef TOMATO64_HAS_BONDING
	/* Advanced > Bonding. bond_list: one record per bond (bond0, bond1, ...),
	 * records split by '>', fields by '<':
	 *   ports<mode<hash<lacp_rate<miimon<min_links<primary
	 * ports is a space-separated list of port ids (ethN); mode is 802.3ad,
	 * balance-xor or active-backup; primary is a port id or empty. An empty
	 * record is an unused bond number.
	 */
	{ "bond_list",			""				},
	{ "bond_steering",		"0"				},	/* 1 = tune packet steering for software bonds */
	/* bond_portgroups: the ports that may be bonded, one group per switch or
	 * stand-alone MAC (groups only order the Bonding page; a bond may span
	 * them, in software). bond_hwxor: ports whose switch offloads static
	 * (balance-xor) bonds, empty where none does. */
#ifdef TOMATO64_BE14000
	{ "bond_portgroups",		"0,2,3,4,5 6,7,8,9 1"		},	/* YT9224, MT7988 switch, 10G eth1 */
	{ "bond_hwxor",			"0,2,3,4,5"			},
#endif /* TOMATO64_BE14000 */
#if defined(TOMATO64_X86_64) || defined(TOMATO64_ARMSR)
	{ "bond_portgroups",		"0,1,2,3,4,5,6,7,8"		},	/* separate NICs; absent ones are hidden (nics) */
	{ "bond_hwxor",			""				},
#endif /* TOMATO64_X86_64 || TOMATO64_ARMSR */
#ifdef TOMATO64_MT6000
	{ "bond_portgroups",		"1,2,3,4,5 0"			},	/* MT7531 switch, WAN MAC */
	{ "bond_hwxor",			""				},
#endif /* TOMATO64_MT6000 */
#ifdef TOMATO64_BPIR3
	{ "bond_portgroups",		"2,3,4,5,6 0 1"			},	/* MT7531 switch, SFP1, SFP2 */
	{ "bond_hwxor",			""				},
#endif /* TOMATO64_BPIR3 */
#ifdef TOMATO64_BE12PRO
	{ "bond_portgroups",		"2,3,4 1 0"			},	/* switch, 2.5G LAN MAC, WAN MAC */
	{ "bond_hwxor",			""				},
#endif /* TOMATO64_BE12PRO */
#if defined(TOMATO64_R5S) || defined(TOMATO64_R6S)
	{ "bond_portgroups",		"0,1,2"				},	/* separate NICs */
	{ "bond_hwxor",			""				},
#endif /* TOMATO64_R5S || TOMATO64_R6S */
#if defined(TOMATO64_MT3600BE) || defined(TOMATO64_BPIR3MINI) || defined(TOMATO64_R76S)
	{ "bond_portgroups",		"0,1"				},	/* separate MACs; port 0 has to leave the WAN first */
	{ "bond_hwxor",			""				},
#endif /* TOMATO64_MT3600BE || TOMATO64_BPIR3MINI || TOMATO64_R76S */
#ifdef TOMATO64_RPI4
	{ "bond_portgroups",		"0,1,2,3,4"			},	/* onboard NIC, USB NICs; absent ones are hidden (nics) */
	{ "bond_hwxor",			""				},
#endif /* TOMATO64_RPI4 */
#endif /* TOMATO64_HAS_BONDING */
	{ "tty_login",			"1"				},

	{ "port0_label",		""				},
	{ "port1_label",		""				},
	{ "port2_label",		""				},
	{ "port3_label",		""				},
	{ "port4_label",		""				},
	{ "port5_label",		""				},
	{ "port6_label",		""				},
	{ "port7_label",		""				},
	{ "port8_label",		""				},
	{ "port9_label",		""				},

#ifdef TOMATO64_HAS_FAN
	{ "fan_mode",			"0"				},	/* 0 = kernel-managed curve, 1 = fixed manual speed */
	{ "fan_pwm",			""				},	/* per-fan "hwmonX:N=duty|auto"; empty = every fan automatic */
	{ "fan_trips",			""				},	/* trip overrides, "zone:trip=millidegrees" comma separated */
	{ "fan_curve",			""				},	/* Super-I/O curve, "hwmonX:N:P=millidegrees/duty" comma separated */
#endif /* TOMATO64_HAS_FAN */

#ifdef TCONFIG_DOCKER
	/* Administration > Docker (rc/docker.c) */
	{ "docker_enable",		"0"				},
	{ "docker_storage",		"0"				},	/* 0 = boot disk (/opt/docker), 1 = partition by UUID */
	{ "docker_uuid",		""				},	/* filesystem UUID when docker_storage=1 */
	{ "docker_pool",		"172.31.0.0/16"			},	/* address pool for stack networks, one /24 each */
	{ "docker_bip",			"172.30.0.1/24"			},	/* docker0 address; kept outside docker_pool */
	{ "docker_stacks",		""				},	/* name<mode<desc>... mode: 0 manual, 1 early, 2 after WAN, 3 late */
	{ "docker_up_timeout",		"180"				},	/* seconds one "compose up" may take */
	{ "docker_late_delay",		"0"				},	/* extra seconds after start_services() before Late stacks */
	{ "docker_access",		""				},	/* owner<inet<lans>... what a container may reach (rc/docker_fw.c) */
	{ "docker_access_def",		"1<"				},	/* inet<lans for containers with no rule: Internet yes, no LANs */
	{ "docker_expose",		""				},	/* on<owner<proto<hport<from<src<desc>... who may reach a published port */
	{ "docker_expose_def",		"br0"				},	/* "from" list for a published port with no rule */
#endif /* TCONFIG_DOCKER */
#endif /* TOMATO64 */
	{ NULL, NULL }
};

/* Translates from, for example, wl0_ (or wl0.1_) to wl_ */
/* Only single digits are currently supported */
static void fix_name(const char *name, char *fixed_name, size_t fixed_len)
{
	char *pSuffix = NULL;

	/* Translate prefix wlx_ and wlx.y_ to wl_ */
	/* Expected inputs are: wld_root, wld.d_root, wld.dd_root
	 * We accept: wld + '_' anywhere
	 */
	pSuffix = strchr(name, '_');

	if ((strncmp(name, "wl", 2) == 0) && isdigit((unsigned char)name[2]) && (pSuffix != NULL)) {
		strlcpy(fixed_name, "wl", fixed_len);
		strlcat(fixed_name, pSuffix, fixed_len);
		return;
	}

	/* No match with above rules: default to input name */
	strlcpy(fixed_name, name, fixed_len);
}

/*
 * Find nvram param name; return pointer which should be treated as const
 * return NULL if not found.
 *
 * NOTE: This routine special-cases the variable wl_bss_enabled. It will
 * return the normal default value if asked for wl_ or wl0_. But it will
 * return 0 if asked for a virtual BSS reference like wl0.1_.
 */
char *nvram_default_get(const char *name)
{
	int idx;
	char fixed_name[NVRAM_MAX_VALUE_LEN];

	fix_name(name, fixed_name, sizeof(fixed_name));
	if (strcmp(fixed_name, "wl_bss_enabled") == 0) {
		if (name[3] == '.' || name[4] == '.') { /* Virtual interface */
			return "0";
		}
	}

#ifdef TCONFIG_BCMARM
#ifndef TCONFIG_BCM7
#ifdef __CONFIG_HSPOT__
	if (strcmp(fixed_name, "wl_bss_hs2_enabled") == 0) {
		if (name[3] == '.' || name[4] == '.') { /* Virtual interface */
			return "0";
		}
	}
#endif /* __CONFIG_HSPOT__ */
#endif /* !TCONFIG_BCM7 */
#endif /* TCONFIG_BCMARM */

	for (idx = 0; router_defaults[idx].name != NULL; idx++) {
		if (strcmp(router_defaults[idx].name, fixed_name) == 0) {
			return router_defaults[idx].value;
		}
	}

	return NULL;
}

/* validate/restore all per-interface related variables */
void nvram_validate_all(char *prefix, bool restore)
{
	struct nvram_tuple *t;
	char tmp[100];
	char *v;

	for (t = router_defaults; t->name; t++) {
		if (!strncmp(t->name, "wl_", 3)) {
			strlcat_r(prefix, &t->name[3], tmp, sizeof(tmp));
			if (!restore && nvram_get(tmp))
				continue;
			v = nvram_get(t->name);
			nvram_set(tmp, v ? v : t->value);
		}
	}
}

/* restore specific per-interface variable */
void nvram_restore_var(char *prefix, char *name)
{
	struct nvram_tuple *t;
	char tmp[100];

	for (t = router_defaults; t->name; t++) {
		if (!strncmp(t->name, "wl_", 3) && !strcmp(&t->name[3], name)) {
			nvram_set(strlcat_r(prefix, name, tmp, sizeof(tmp)), t->value);
			break;
		}
	}
}
