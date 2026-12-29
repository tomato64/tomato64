/*
 * Tomato64 bcm53xx: per-board facts that a single bcm53xx image has to
 * decide at run time, because one build serves every Northstar board.
 *
 * The board is identified from the device tree, which the bootloader-side
 * image already selected (one TRX per DTB, see board/arm/bcm53xx).
 *
 * So far the only split is the WiFi driver:
 *   - most boards (R7000 and friends: BCM4360 radios) run broadcom-wl's wl.ko;
 *   - the Netgear R8000 and R7900 have three BCM43602 full-dongle radios,
 *     which FreshTomato drives with Broadcom's DHD, and run broadcom-wl's
 *     dhd.ko.
 *
 * On the wl.ko boards the user can pick the open b43-next driver instead
 * (bcm53xx_wifi=b43, Advanced > Miscellaneous). It is a mac80211 driver: its
 * radios are phyN, run by the OpenWrt WiFi stack like a USB dongle's.
 */

#include "rc.h"

#include <dirent.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <linux/sockios.h>

/* Is <compat> one of the strings in /proc/device-tree/compatible? */
static int dt_compatible(const char *compat)
{
	char buf[256];
	ssize_t n;
	int fd, i;

	if ((fd = open("/proc/device-tree/compatible", O_RDONLY)) < 0)
		return 0;
	n = read(fd, buf, sizeof(buf) - 1);
	close(fd);
	if (n <= 0)
		return 0;
	buf[n] = '\0';

	/* NUL-separated list */
	for (i = 0; i < n; i += strlen(buf + i) + 1) {
		if (!strcmp(buf + i, compat))
			return 1;
	}
	return 0;
}

/* Three BCM43602 full-dongle radios: dhd.ko instead of wl.ko. */
int bcm53xx_board_dhd(void)
{
	return dt_compatible("netgear,r8000") || dt_compatible("netgear,r7900");
}

/*
 * WLC_GET_INSTANCE (14) on <ifname>, the radio's wl unit, or -1.
 */
/*
 * A wl ioctl in dhd.ko's 28-byte dhd_ioctl_t form, ->driver zero (= for the
 * dongle). Self-contained so the load path does not depend on libshared.
 */
static int dhd_wl_ioctl(const char *ifname, int cmd, void *buf, int len)
{
	struct {
		unsigned int cmd;
		void *buf;
		unsigned int len;
		unsigned char set;
		unsigned int used, needed, driver;
	} ioc;
	struct ifreq ifr;
	int s, r;

	if ((s = socket(AF_INET, SOCK_DGRAM, 0)) < 0)
		return -1;
	memset(&ioc, 0, sizeof(ioc));
	ioc.cmd = cmd;
	ioc.buf = buf;
	ioc.len = len;
	memset(&ifr, 0, sizeof(ifr));
	strlcpy(ifr.ifr_name, ifname, sizeof(ifr.ifr_name));
	ifr.ifr_data = (caddr_t)&ioc;
	r = ioctl(s, SIOCDEVPRIVATE, &ifr);
	close(s);
	return r;
}

static int wl_instance(const char *ifname)
{
	int unit = -1;

	if (dhd_wl_ioctl(ifname, 14 /* WLC_GET_INSTANCE */, &unit, sizeof(unit)) < 0)
		return -1;
	return unit;
}

static int if_rename(const char *from, const char *to)
{
	struct ifreq ifr;
	int s, r;

	if ((s = socket(AF_INET, SOCK_DGRAM, 0)) < 0)
		return -1;
	memset(&ifr, 0, sizeof(ifr));
	strlcpy(ifr.ifr_name, from, sizeof(ifr.ifr_name));
	strlcpy(ifr.ifr_newname, to, sizeof(ifr.ifr_newname));
	r = ioctl(s, SIOCSIFNAME, &ifr);
	close(s);
	return r;
}

/*
 * dhd.ko names its interfaces wl0..wl2 in PCI probe order, but the dongle
 * firmware numbers the radios itself and every wl ioctl, wlconf and nas use
 * that number (WLC_GET_INSTANCE) as the wl<N>_ NVRAM unit. On the R8000:
 *   probe order  pcie0 bus 1 (5 GHz high) = unit 1
 *                pcie1 bus 3 (2.4 GHz)    = unit 0
 *                pcie1 bus 4 (5 GHz low)  = unit 2
 * which is also FreshTomato's wl0/wl1/wl2. Rename so wl<N> is unit N.
 */
static void dhd_name_by_unit(void)
{
	char from[IFNAMSIZ], to[IFNAMSIZ];
	int unit[3], i;

	for (i = 0; i < 3; i++) {
		snprintf(from, sizeof(from), "wl%d", i);
		unit[i] = wl_instance(from);
		if (unit[i] < 0 || unit[i] > 2) {
			syslog(LOG_WARNING, "dhd: no unit for %s, leaving names alone", from);
			return;
		}
	}
	for (i = 0; i < 3; i++) {
		snprintf(from, sizeof(from), "wl%d", i);
		snprintf(to, sizeof(to), "wlt%d", i);
		if_rename(from, to);
	}
	for (i = 0; i < 3; i++) {
		snprintf(from, sizeof(from), "wlt%d", i);
		snprintf(to, sizeof(to), "wl%d", unit[i]);
		if (if_rename(from, to) < 0)
			syslog(LOG_ERR, "dhd: cannot rename %s to %s", from, to);
	}

	/*
	 * Leave every radio down for rc. dhd.o can bring a radio up during
	 * its own init (the R8000's wl2 came up that way), and wlconf_pre()'s
	 * "wl vhtmode 1" is refused with "Not down" on a radio that is up -
	 * wl2 then ran without VHT, 20/40 MHz only, and wlconf could not set
	 * its 40/80 chanspec.
	 */
	for (i = 0; i < 3; i++) {
		snprintf(to, sizeof(to), "wl%d", i);
		dhd_wl_ioctl(to, 3 /* WLC_DOWN */, NULL, 0);
	}
}

/* Read a hex sysfs attribute of PCI device <dev>, 0 on error. */
static unsigned int pci_attr(const char *dev, const char *attr)
{
	char path[128], buf[16];

	snprintf(path, sizeof(path), "/sys/bus/pci/devices/%s/%s", dev, attr);
	if (f_read_string(path, buf, sizeof(buf)) <= 0)
		return 0;
	return strtoul(buf, NULL, 16);
}

/* How many Broadcom WiFi PCI devices have a driver bound? */
static int bound_radios(void)
{
	char path[128];
	struct dirent *de;
	DIR *dir;
	int n = 0;

	if (!(dir = opendir("/sys/bus/pci/devices")))
		return 0;
	while ((de = readdir(dir))) {
		if (de->d_name[0] == '.')
			continue;
		if (pci_attr(de->d_name, "vendor") != 0x14e4 || (pci_attr(de->d_name, "class") >> 8) != 0x0280)
			continue;
		snprintf(path, sizeof(path), "/sys/bus/pci/devices/%s/driver", de->d_name);
		if (access(path, F_OK) == 0)
			n++;
	}
	closedir(dir);
	return n;
}

/*
 * Load b43-next if the user selected it. Called once at boot, before load_wl():
 * wl.ko and b43-next want the same PCI devices and the first one loaded keeps
 * them, so changing driver takes a reboot.
 *
 * The PCI devices are bound when modprobe returns, but the PHYs only appear
 * once their firmware is loaded; wifi_phy_count_expected makes start_wifi.sh
 * wait for them.
 */
void bcm53xx_load_b43(void)
{
	char buf[8];
	int radios = 0;

	if (nvram_match("bcm53xx_wifi", "b43") && !bcm53xx_board_dhd()) {
		modprobe("b43-next");
		radios = bound_radios();
		if (!radios)
			syslog(LOG_ERR, "b43-next found no radio it can drive, using wl.ko");
	}
	snprintf(buf, sizeof(buf), "%d", radios);
	nvram_set("wifi_phy_count_expected", buf);
}

/*
 * The WiFi driver module for this board, and its arguments.
 *
 * load_wl() runs before LAN/WAN come up, so a hang in dhd.ko would leave the
 * router unreachable. dhd_boot_load=0 skips it, for recovery or bring-up of
 * a new dhd board; it can then be loaded by hand:
 *   insmod /lib/modules/$(uname -r)/updates/dhd.ko iface_name=wl instance_base=0
 *
 * load_wl() runs on every LAN start, so an already loaded dhd is left alone:
 * FreshTomato loads DHD once and never unloads it either.
 */
void bcm53xx_load_wl(void)
{
	if (bcm53xx_board_dhd()) {
		if (access("/sys/module/dhd", F_OK) == 0)
			return;
		if (nvram_match("dhd_boot_load", "0")) {
			syslog(LOG_INFO, "dhd.ko not loaded (dhd_boot_load=0)");
			return;
		}
		if (modprobe("dhd", "iface_name=wl", "instance_base=0") == 0)
			dhd_name_by_unit();
	} else {
		/* b43-next has the radios (or, on a later LAN start, wl.ko) */
		if (access("/sys/module/b43_next", F_OK) == 0 && bound_radios())
			return;
		modprobe("wl", "intf_name=wl%d");
	}
}

void bcm53xx_unload_wl(void)
{
	/* Neither driver is unloaded: wl.ko as upstream does by default
	 * (unloading it can cause problems on some routers, see unload_wl()),
	 * dhd.ko as FreshTomato's DHDAP builds do. */
}

/*
 * R7000, R6900, R6400, EA6900 and EA6500 v2: wl1 is the 5 GHz radio, but wl_defaults() has just given
 * it the generic wl_channel, 6. wl.ko refuses that (Bad Channel) and falls
 * back to channel 36 at 20 MHz. A 2.4 GHz channel is never a user's choice here, so
 * it is what marks the defaults as not applied yet; 0 is auto and is kept.
 * Values are FreshTomato's, from set_ac_wifi_channel_defaults().
 */
static void wl1_5g_defaults(void)
{
	int channel = nvram_get_int("wl1_channel");

	if (channel < 1 || channel > 14)
		return;

	nvram_set("wl1_bw_cap", "7");
	nvram_set("wl1_chanspec", "36/80");
	nvram_set("wl1_channel", "36");
	nvram_set("wl1_nbw", "80");
	nvram_set("wl1_nbw_cap", "3");
	nvram_set("wl1_nctrlsb", "lower");
}

/*
 * NVRAM defaults that differ from the generic bcm53xx ones in defaults.c,
 * applied once per board (t_fix1 marks it done, as FreshTomato does), before
 * wl_defaults() fills in every wlN_ unit listed in wl_ifnames.
 *
 * R8000/R7900, units as FreshTomato numbers them (dhd_name_by_unit() makes
 * the interface names match; nband is also what defaults.c forces):
 *   wl0  2.4 GHz            (devpath1=pcie/2/3, "1:")
 *   wl1  5 GHz high, 100+   (devpath0=pcie/1/1, "0:")
 *   wl2  5 GHz low, 36-64   (devpath2=pcie/2/4, "2:")
 * Verified on hardware 2026-12-19 (wl band / chanspecs per unit). Channel
 * defaults are FreshTomato's R8000 ones.
 */
void bcm53xx_board_defaults(void)
{
	if (dt_compatible("netgear,r7000") || dt_compatible("netgear,r6900") || dt_compatible("netgear,r6400") ||
	    dt_compatible("linksys,ea6900") || dt_compatible("linksys,ea6500-v2"))
		wl1_5g_defaults();

	/* R6400 and EA6500 v2: wl0 is a BCM4331, 802.11n only. As in FreshTomato, do not have
	 * wlconf_pre() enable vhtmode on it. */
	if (dt_compatible("netgear,r6400") || dt_compatible("linksys,ea6500-v2"))
		nvram_set("wl0_vreqd", "0");

	if (!bcm53xx_board_dhd())
		return;

	/* no band steering here: bsd is built for wl.ko's two radios. Every
	 * boot, in case the setting came with another router's configuration. */
	if (nvram_get_int("smart_connect_x"))
		nvram_set("smart_connect_x", "0");

	if (nvram_match("t_fix1", "R8000"))
		return;

	nvram_set("wl_ifnames", "wl0 wl1 wl2");
	nvram_set("lan_ifnames", "eth1 eth2 eth3 eth4 wl0 wl1 wl2");
	nvram_set("wl0_ifname", "wl0");
	nvram_set("wl1_ifname", "wl1");
	nvram_set("wl2_ifname", "wl2");
	nvram_set("wl0_vifnames", "wl0.1 wl0.2 wl0.3");
	nvram_set("wl1_vifnames", "wl1.1 wl1.2 wl1.3");
	nvram_set("wl2_vifnames", "wl2.1 wl2.2 wl2.3");

	/* wl0 - 2.4 GHz */
	nvram_set("wl0_nband", "2");
	nvram_set("wl0_bw_cap", "3");
	nvram_set("wl0_chanspec", "6u");
	nvram_set("wl0_channel", "6");
	nvram_set("wl0_nbw", "40");
	nvram_set("wl0_nctrlsb", "upper");
	/* wl1 - 5 GHz high */
	nvram_set("wl1_nband", "1");
	nvram_set("wl1_bw_cap", "7");
	nvram_set("wl1_chanspec", "100/80");
	nvram_set("wl1_channel", "100");
	nvram_set("wl1_nbw", "80");
	nvram_set("wl1_nbw_cap", "3");
	nvram_set("wl1_nctrlsb", "lower");
	nvram_set("wl1_ssid", "FreshTomato50");
	/* wl2 - 5 GHz low */
	nvram_set("wl2_nband", "1");
	nvram_set("wl2_bw_cap", "7");
	nvram_set("wl2_chanspec", "40/80");
	nvram_set("wl2_channel", "40");
	nvram_set("wl2_nbw", "80");
	nvram_set("wl2_nbw_cap", "3");
	nvram_set("wl2_nctrlsb", "upper");
	nvram_set("wl2_ssid", "FreshTomato50-2");

	nvram_set("t_fix1", "R8000");
}
