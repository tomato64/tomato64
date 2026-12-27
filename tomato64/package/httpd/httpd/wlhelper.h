/*
 * wlhelper.h - WiFi helper functions for TOMATO64
 *
 * Tomato Firmware
 * Copyright (C) 2025
 *
 * This file contains helper functions for working with WiFi interfaces
 * in TOMATO64, replacing shell script implementations with native C code.
 */

#ifndef __WLHELPER_H__
#define __WLHELPER_H__

#ifdef TOMATO64

#include <stddef.h>

/*
 * Get noise level for a given interface using iwinfo
 *
 * @param ifname: Interface name (e.g., "phy0-ap0")
 * @return: Noise level in dBm, or -99 if unknown/error
 */
int wlhelper_get_noise_level(const char *ifname);

/*
 * Get interface name for a given PHY and interface index
 *
 * Reads from nvram wifi_phy{phy}iface{iface}_ifname or uses default
 * format phy{phy}-ap{iface}
 *
 * @param phy: PHY index (0, 1, 2, ...)
 * @param iface: Interface index (0, 1, 2, ...)
 * @param ifname: Output buffer for interface name
 * @param size: Size of output buffer
 */
void wlhelper_get_ifname(int phy, int iface, char *ifname, size_t size);

#ifdef TOMATO64_BCM53XX
/*
 * Which driver runs the built-in radios
 *
 * @return: 1 if b43-next (mac80211, everything in this file applies), 0 if wl.ko
 */
int wlhelper_b43_next(void);
#endif /* TOMATO64_BCM53XX */

/*
 * Count number of WiFi PHYs by checking nvram
 *
 * First checks wifi_phy_count (set by wlconfig during hotplug).
 * If not set, falls back to device-specific defaults (matches defaults.c).
 *
 * @return: Number of PHYs (device-specific: MT6000/BPI-R3/BPI-R3Mini=2, unknown=0)
 */
int wlhelper_count_phys(void);

/*
 * Check if an interface is enabled
 *
 * @param phy: PHY index
 * @param iface: Interface index
 * @return: 1 if enabled, 0 otherwise
 */
int wlhelper_is_iface_enabled(int phy, int iface);

/*
 * Get the mode of an interface (ap, sta, etc.)
 *
 * @param phy: PHY index
 * @param iface: Interface index
 * @return: Mode string from nvram, or NULL if not set
 */
const char* wlhelper_get_iface_mode(int phy, int iface);

/*
 * Get number of interfaces for a given PHY
 *
 * @param phy: PHY index
 * @return: Number of interfaces configured for this PHY
 */
int wlhelper_get_iface_count(int phy);

/*
 * Execute iwinfo command and get output
 *
 * This is a helper function to call iwinfo commands and parse output.
 * Used internally by other wlhelper functions.
 *
 * @param ifname: Interface name
 * @param command: iwinfo command (e.g., "info", "scan")
 * @param output: Buffer to store output
 * @param output_size: Size of output buffer
 * @return: 0 on success, -1 on error
 */
int wlhelper_exec_iwinfo(const char *ifname, const char *command,
                         char *output, size_t output_size);

/*
 * Get a specific field from iwinfo info output
 *
 * Parses iwinfo <iface> info output for a specific field.
 * Example: wlhelper_get_iwinfo_field("phy0-ap0", "PHY name:", value, sizeof(value))
 *
 * @param ifname: Interface name
 * @param field_name: Field to search for (e.g., "PHY name:", "Channel:")
 * @param value: Output buffer for field value
 * @param value_size: Size of value buffer
 * @return: 0 on success, -1 on error or field not found
 */
int wlhelper_get_iwinfo_field(const char *ifname, const char *field_name,
                               char *value, size_t value_size);

/*
 * Get MAC address for an interface from sysfs
 *
 * Reads /sys/class/net/<ifname>/address
 *
 * @param ifname: Interface name
 * @param mac: Output buffer for MAC address (e.g., "AA:BB:CC:DD:EE:FF")
 * @param mac_size: Size of mac buffer (should be at least 18 bytes)
 * @return: 0 on success, -1 on error
 */
int wlhelper_get_mac_address(const char *ifname, char *mac, size_t mac_size);

/*
 * Check if a network interface exists
 *
 * Checks if /sys/class/net/<ifname>/address exists
 *
 * @param ifname: Interface name
 * @return: 1 if exists, 0 if not
 */
int wlhelper_iface_exists(const char *ifname);

/*
 * Get channel statistics from iwinfo
 *
 * Parses iwinfo info output to extract channel, mhz, nbw, noise, and rate.
 * Works for any interface mode. An interface that is up but not (yet)
 * associated reports "Channel: unknown" and yields zeros, not an error.
 *
 * @param ifname: Interface name
 * @param channel: Output for channel number
 * @param mhz: Output for frequency in MHz (e.g., 2412, 5180)
 * @param nbw: Output for channel bandwidth (20, 40, 80, 160, or 0 for NOHT)
 * @param noise: Output for noise level in dBm (-99 if unknown)
 * @param rate: Output for bit rate in Mbit/s (0.0 if unknown, can be decimal like 864.6)
 * @param center: Output for the centre channel, 0 when not reported; may be NULL
 * @param proto: Output for the operating generation ("11ax", ...); may be NULL
 * @param proto_size: Size of the proto buffer
 * @param signal: Output for the signal in dBm, 0 if unknown; may be NULL. Only
 *                meaningful on a client interface, where it is the upstream AP
 * @return: 0 on success, -1 on error
 */
int wlhelper_get_channel_stats(const char *ifname, int *channel, int *mhz,
                                 int *nbw, int *noise, float *rate,
                                 int *center, char *proto, size_t proto_size,
                                 int *signal);

/*
 * Station (client) information structure
 */
struct wlhelper_station_info {
	char mac[18];           /* MAC address in uppercase (AA:BB:CC:DD:EE:FF) */
	int signal;             /* Signal strength in dBm */
	int tx_bitrate;         /* TX bitrate in kbit/s (multiplied by 1000) */
	int rx_bitrate;         /* RX bitrate in kbit/s (multiplied by 1000) */
	int connected_time;     /* Connected time in seconds */
	char mesh_plink[16];    /* 802.11s peer link state ("ESTAB", ...), empty off-mesh */
};

/*
 * Callback function type for processing each station
 *
 * @param ifname: Interface name
 * @param phy: PHY index
 * @param station: Station information
 * @param user_data: User-provided data pointer
 * @return: 0 to continue, non-zero to stop iteration
 */
typedef int (*wlhelper_station_callback)(const char *ifname, int phy,
                                          const struct wlhelper_station_info *station,
                                          void *user_data);

/*
 * Iterate through all connected stations on an interface
 *
 * Parses output from 'iw <ifname> station dump' and calls the callback
 * for each connected station. On an AP these are its clients, on a client
 * interface the one upstream AP, and on a mesh point its peers.
 *
 * @param ifname: Interface name
 * @param phy: PHY index (passed to callback)
 * @param callback: Function to call for each station
 * @param user_data: User data to pass to callback
 * @return: Number of stations found, or -1 on error
 */
int wlhelper_foreach_station(const char *ifname, int phy,
                               wlhelper_station_callback callback,
                               void *user_data);

/*
 * Filter flags for wlhelper_foreach_interface()
 */
#define WLHELPER_FILTER_NONE     0
#define WLHELPER_FILTER_ENABLED  (1 << 0)  /* Only enabled interfaces */
#define WLHELPER_FILTER_AP_MODE  (1 << 1)  /* Only AP mode interfaces */
#define WLHELPER_FILTER_STA_MODE (1 << 2)  /* Only STA mode interfaces */

/*
 * Name an interface mode the way the web UI expects it
 *
 * The pages inherited from Tomato key off the Broadcom mode names, so the
 * nvram wifi_phy{phy}iface{iface}_mode value is translated: "bridge" becomes
 * "wet" (wireless ethernet bridge), "ap", "sta" and "mesh" are kept, and
 * anything unset reads as "ap".
 *
 * @param phy: PHY index
 * @param iface: Interface index
 * @return: "ap", "sta", "wet" or "mesh"
 */
const char *wlhelper_get_iface_wmode(int phy, int iface);

/* An MLD has at most one link per radio; 802.11be allows 15 */
#define WLHELPER_MLO_MAX_LINKS 4

/*
 * One link of a Wi-Fi 7 MLO access point, from 'iw dev <ifname> info'
 */
struct wlhelper_mlo_link {
	int id;                 /* MLO link id, which is the radio index on the wiphy */
	char addr[18];          /* the link's own address, the BSSID clients see on that band */
	int mhz;                /* 0 while the link is not beaconing (DFS CAC, NO-IR, ...) */
	int channel;
	int width;              /* MHz */
	int center;             /* centre channel, 0 if unknown */
};

/*
 * One row of the per-interface status tables
 *
 * The pages read wl_ifaces, wl_bands, wlnoise, wlstats, wl_info and wldev by
 * a shared index, one row per interface. An MLO access point is a single
 * interface whose links run on several radios at once, so it gets one row per
 * link: each reports its own band, channel, noise and clients, while the
 * settings (SSID, security, ...) all come from the one interface.
 */
struct wlhelper_wif {
	int phy;                /* logical phy owning the wifi_phy{phy}iface{iface}_* settings */
	int iface;
	int radio;              /* logical phy this row reports on: phy, or an MLO link's radio */
	int link;               /* index into mlo below, -1 on an ordinary interface */
	const char *ifname;
	struct wlhelper_mlo_link mlo;   /* valid when link >= 0 */
};

/*
 * Callback function type for iterating through interfaces
 *
 * @param w: The interface, or one link of an MLO interface
 * @param user_data: User-provided data pointer
 * @return: 0 to continue iteration, non-zero to stop
 */
typedef int (*wlhelper_iface_callback)(const struct wlhelper_wif *w, void *user_data);

/*
 * Iterate through WiFi interfaces with optional filtering
 *
 * This function eliminates the need for duplicate PHY/interface iteration
 * loops by providing a single callback-based iterator with filtering. An
 * MLO access point is visited once per link (see struct wlhelper_wif).
 *
 * Example usage:
 *   wlhelper_foreach_interface(WLHELPER_FILTER_ENABLED | WLHELPER_FILTER_AP_MODE,
 *                               my_callback, &my_data);
 *
 * @param filter_flags: Bitmask of WLHELPER_FILTER_* flags
 * @param callback: Function to call for each matching interface
 * @param user_data: User data to pass to callback
 * @return: Number of interfaces processed (callback called), or -1 on error
 */
int wlhelper_foreach_interface(int filter_flags, wlhelper_iface_callback callback, void *user_data);

/*
 * Wi-Fi 7 MLO helpers (wlmlo.c)
 *
 * The wlhelper_wif_* calls take a row from wlhelper_foreach_interface() and
 * answer for that row's radio: on an ordinary interface they are the plain
 * wlhelper_* calls on its ifname, on an MLO link they read that link only.
 */

/*
 * List the links of an MLO access point
 *
 * @return: Number of links stored, 0 if this is not an MLO interface (or it
 *          is not up as one, e.g. after start_wifi.sh fell back to one radio)
 */
int wlhelper_mlo_links(int phy, int iface, const char *ifname,
                       struct wlhelper_mlo_link *links, int max);

/*
 * Logical phy (radio) an MLO link runs on, or -1 if it cannot be told
 */
int wlhelper_mlo_link_radio(int phy, int link_id);

int wlhelper_wif_channel_stats(const struct wlhelper_wif *w, int *channel, int *mhz,
                               int *nbw, int *noise, float *rate,
                               int *center, char *proto, size_t proto_size,
                               int *signal);
int wlhelper_wif_noise(const struct wlhelper_wif *w);
int wlhelper_wif_bssid(const struct wlhelper_wif *w, char *mac, size_t mac_size);
int wlhelper_wif_foreach_station(const struct wlhelper_wif *w,
                                 wlhelper_station_callback callback,
                                 void *user_data);

/*
 * Maximum length of an SSID as reported by iwinfo (32 octets + NUL)
 */
#define WLHELPER_SSID_SIZE 33

/*
 * One BSS as returned by 'iwinfo <ifname> scan'
 *
 * The channel width and the centre channel are resolved across the
 * HT/VHT/HE/EHT operation blocks, most capable block first, so 'width' is
 * always one of 20/40/80/160/320 and never one of the ambiguous strings
 * iwinfo prints ("40 MHz or higher", "20 or 40 MHz").
 */
struct wlhelper_scan_entry {
	char bssid[18];                 /* AA:BB:CC:DD:EE:FF */
	char ssid[WLHELPER_SSID_SIZE];  /* empty for a hidden BSS */
	int signal;                     /* dBm, 0 if unknown */
	int quality;                    /* 0..100, -1 if unknown */
	int channel;                    /* control (primary) channel */
	int center_chan;                /* centre channel, == channel for 20 MHz */
	int width;                      /* 20, 40, 80, 160 or 320 */
	int mhz;                        /* frequency of the control channel */
	const char *band;               /* "2.4", "5" or "6" */
	const char *mode;               /* "ap", "mesh" or "adhoc" */
	const char *proto;              /* "11a".."11be", for the 802.11 column */
	char security[80];              /* e.g. "WPA2-Personal" */
	char cipher[32];                /* e.g. "AES" */
};

/*
 * Callback function type for processing each scanned BSS
 *
 * @param entry: The BSS just parsed (only valid during the call)
 * @param user_data: User-provided data pointer
 * @return: 0 to continue, non-zero to stop iteration
 */
typedef int (*wlhelper_scan_callback)(const struct wlhelper_scan_entry *entry, void *user_data);

/*
 * Run a site survey on an interface and iterate over the results
 *
 * Wraps 'iwinfo <ifname> scan'. iwinfo takes care of scanning from an AP mode
 * radio: it queries the wpa_supplicant control socket when there is one, and
 * otherwise spawns a temporary station vif, only taking the AP down when the
 * driver cannot bring up a second interface.
 *
 * A scan blocks for several seconds, so results are cached per interface in
 * /var/tmp and re-used for WLHELPER_SCAN_CACHE_SEC. Pass force to ignore the
 * cache.
 *
 * @param ifname: Interface name to scan from (e.g. "phy0-ap0")
 * @param force: Non-zero to bypass the result cache
 * @param callback: Function to call for each BSS found
 * @param user_data: User data to pass to callback
 * @return: Number of BSSes reported, or -1 on error
 */
int wlhelper_foreach_scan_result(const char *ifname, int force,
                                  wlhelper_scan_callback callback, void *user_data);

/*
 * How long a cached scan result stays usable, in seconds
 */
#define WLHELPER_SCAN_CACHE_SEC 10

/*
 * wlhelper_foreach_scan_result() return value for a scan the kernel refused
 *
 * mac80211 rejects an off-channel scan with -EBUSY while any interface holds a
 * channel that needs radar monitoring, unless the regulatory domain permits
 * pre-CAC (ETSI only). A 160 MHz channel on 5 GHz normally spans DFS
 * sub-channels, so surveying is unavailable for as long as the radio stays
 * that wide. iwinfo reports this as "Scanning not possible", as opposed to
 * "No scan results" for a scan that ran and found nothing.
 */
#define WLHELPER_SCAN_REFUSED (-2)

#endif /* TOMATO64 */

#endif /* __WLHELPER_H__ */
