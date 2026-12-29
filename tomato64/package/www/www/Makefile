INSTALLDIR=$(TARGET_DIR)

unexport GIT_DIR
HASH=$(shell git rev-parse HEAD)
HASH_SHORT=$(shell git rev-parse --short HEAD)

# Seven-character commit ID embedded in the GUI during image creation.
# It may be overridden by the build environment, e.g. GIT_HASH=1234567.
GIT_HASH ?= $(shell hash=$$(git -C "$(CURDIR)" rev-parse --verify HEAD 2>/dev/null); \
	if [ -n "$$hash" ]; then printf '%.7s' "$$hash"; else printf 'unknown'; fi)

ifeq ($(PLATFORM_BCM53XX),y)
CONFIG_BCMWL5  := y
CONFIG_BCMWL6  := y
CONFIG_BCMWL6A := y
endif


all:

clean:

install:
#	rm -rf $(INSTALLDIR)/www
# /www is shared: apcupsd installs its CGIs into www/apcupsd, so wiping the tree drops them on a partial www rebuild. Everything below overwrites in place.
	mkdir -p $(INSTALLDIR)/www

	cp *.gif *.png *.ico *.html *.php robots.txt $(INSTALLDIR)/www

# Squish some of the files by trimming whitespace...
	for F in $(wildcard *.js *.jsx); do \
		sed '/^\/\*\s*$$/,/\*\//! { s/^\s\+//; s/\s\+$$//; /^\/\/ --\+\s*/d; /^$$/d }' < $$F > $(INSTALLDIR)/www/$$F; \
	done

	for F in $(wildcard *.css); do \
		sed '/^\/\*\s*$$/,/\*\//! { s/\s\+/ /g; s/^\s\+//; s/\s\+$$//; /^$$/d }' < $$F > $(INSTALLDIR)/www/$$F; \
	done

# remove comments in between REMOVE-BEGIN and REMOVE-END, and compress whitespace
	for F in $(wildcard *.asp *.svg); do \
		sed	-e "/REMOVE-BEGIN/,/REMOVE-END/d" \
			-e "s,<!-- / / / -->,," \
			-e "s,\x0d,," \
			-e "s,^\s\+,," \
			-e "/^$$/d" \
			-e "/^<!--$$/,/^-->$$/d" \
			-e "/^<!--$$/,/^-->$$/! { s,^\s\+, , }" $$F > $(INSTALLDIR)/www/$$F; \
	done

# Replace the build-time placeholder in all ASP pages after squashing.
	sed -i $(INSTALLDIR)/www/*.asp -e "s,@GIT_HASH@,$(GIT_HASH),g"

# Remove legacy ARM-only themes from MIPS images
ifneq ($(TCONFIG_BCMARM),y)
	rm -f \
		$(INSTALLDIR)/www/asus-bg.png \
		$(INSTALLDIR)/www/asus.css \
		$(INSTALLDIR)/www/asus.png \
		$(INSTALLDIR)/www/asusred.css \
		$(INSTALLDIR)/www/asusred_logo.png \
		$(INSTALLDIR)/www/black.css \
		$(INSTALLDIR)/www/blue.css \
		$(INSTALLDIR)/www/bluegreen.css \
		$(INSTALLDIR)/www/bluegreen2.css \
		$(INSTALLDIR)/www/brown.css \
		$(INSTALLDIR)/www/cyan.css \
		$(INSTALLDIR)/www/linksysred.css \
		$(INSTALLDIR)/www/linksysred_logo.png \
		$(INSTALLDIR)/www/olive.css \
		$(INSTALLDIR)/www/pumpkin.css \
		$(INSTALLDIR)/www/red_bg.gif \
		$(INSTALLDIR)/www/rtn66u.css \
		$(INSTALLDIR)/www/rtn66u.png \
		$(INSTALLDIR)/www/tomatousb.png \
		$(INSTALLDIR)/www/usbred.css \
		$(INSTALLDIR)/www/white_arrow.gif
endif

# Distinguish version
ifneq ($(TCONFIG_BCMARM),y)
	sed -i $(INSTALLDIR)/www/status-overview.asp -e "/BCMARM-BEGIN/,/BCMARM-END/d"
	sed -i $(INSTALLDIR)/www/admin-access.asp -e "/BCMARM-BEGIN/,/BCMARM-END/d"
	sed -i $(INSTALLDIR)/www/admin-buttons.asp -e "/BCMARM-BEGIN/,/BCMARM-END/d"
	sed -i $(INSTALLDIR)/www/qos-classify.asp -e "/BCMARM-BEGIN/,/BCMARM-END/d"
	sed -i $(INSTALLDIR)/www/qos-graphs.asp -e "/BCMARM-BEGIN/,/BCMARM-END/d"
	sed -i $(INSTALLDIR)/www/qos-settings.asp -e "/BCMARM-BEGIN/,/BCMARM-END/d"
	sed -i $(INSTALLDIR)/www/qos-detailed.asp -e "/BCMARM-BEGIN/,/BCMARM-END/d"
	sed -i $(INSTALLDIR)/www/qos-ctrate.asp -e "/BCMARM-BEGIN/,/BCMARM-END/d"
	sed -i $(INSTALLDIR)/www/nas-usb.asp -e "/BCMARM-BEGIN/,/BCMARM-END/d"
	sed -i $(INSTALLDIR)/www/nas-samba.asp -e "/BCMARM-BEGIN/,/BCMARM-END/d"
	sed -i $(INSTALLDIR)/www/advanced-wireless.asp -e "/BCMARM-BEGIN/,/BCMARM-END/d"
else
	sed -i $(INSTALLDIR)/www/status-overview.asp -e "/BCMARM-NO-BEGIN/,/BCMARM-NO-END/d"
	sed -i $(INSTALLDIR)/www/admin-buttons.asp -e "/BCMARM-NO-BEGIN/,/BCMARM-NO-END/d"
	sed -i $(INSTALLDIR)/www/qos-graphs.asp -e "/BCMARM-NO-BEGIN/,/BCMARM-NO-END/d"
	sed -i $(INSTALLDIR)/www/qos-settings.asp -e "/BCMARM-NO-BEGIN/,/BCMARM-NO-END/d"
	sed -i $(INSTALLDIR)/www/nas-usb.asp -e "/BCMARM-NO-BEGIN/,/BCMARM-NO-END/d"
	sed -i $(INSTALLDIR)/www/advanced-wireless.asp -e "/BCMARM-NO-BEGIN/,/BCMARM-NO-END/d"
endif

# Distinguish the VLAN version page that needs to be added
ifeq ($(filter y,$(TCONFIG_RTNPLUS) $(TCONFIG_TOMATO64)),)
	sed -i $(INSTALLDIR)/www/advanced-vlan.asp -e "/RTNPLUS-BEGIN/,/RTNPLUS-END/d"
else
	sed -i $(INSTALLDIR)/www/advanced-vlan.asp -e "/RTNPLUS-NO-BEGIN/,/RTNPLUS-NO-END/d"
endif
ifeq ($(filter y,$(TCONFIG_BCMARM) $(TCONFIG_TOMATO64)),)
	sed -i $(INSTALLDIR)/www/advanced-vlan.asp -e "/BCMARM-BEGIN/,/BCMARM-END/d"
else
	sed -i $(INSTALLDIR)/www/advanced-vlan.asp -e "/BCMARM-NO-BEGIN/,/BCMARM-NO-END/d"
endif
ifeq ($(or $(TCONFIG_BCMARM),$(TCONFIG_MIPSR2),$(TCONFIG_TOMATO64)),y)
	sed -i $(INSTALLDIR)/www/advanced-vlan.asp -e "/MIPSR2P-NO-BEGIN/,/MIPSR2P-NO-END/d"
else
	sed -i $(INSTALLDIR)/www/advanced-vlan.asp -e "/MIPSR2P-BEGIN/,/MIPSR2P-END/d"
endif

# Only expose Layer 7 controls when L7 support is configured in.
ifneq ($(TCONFIG_L7),y)
	sed -i $(INSTALLDIR)/www/advanced-ctnf.asp -e "/L7-BEGIN/,/L7-END/d"
	sed -i $(INSTALLDIR)/www/qos-classify.asp -e "/L7-BEGIN/,/L7-END/d"
	sed -i $(INSTALLDIR)/www/restrict-edit.asp -e "/L7-BEGIN/,/L7-END/d"
else
	sed -i $(INSTALLDIR)/www/advanced-ctnf.asp -e "/L7-NO-BEGIN/,/L7-NO-END/d"
	sed -i $(INSTALLDIR)/www/qos-classify.asp -e "/L7-NO-BEGIN/,/L7-NO-END/d"
	sed -i $(INSTALLDIR)/www/restrict-edit.asp -e "/L7-NO-BEGIN/,/L7-NO-END/d"
endif

# Only include the CIFS pages if CIFS is configured in.
ifneq ($(TCONFIG_CIFS),y)
	rm -f $(INSTALLDIR)/www/admin-cifs.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/CIFS-BEGIN/,/CIFS-END/d"
	sed -i $(INSTALLDIR)/www/admin-bwm.asp -e "/CIFS-BEGIN/,/CIFS-END/d"
	sed -i $(INSTALLDIR)/www/admin-iptraffic.asp -e "/CIFS-BEGIN/,/CIFS-END/d"
	sed -i $(INSTALLDIR)/www/admin-stats.js -e "/CIFS-BEGIN/,/CIFS-END/d"
	sed -i $(INSTALLDIR)/www/nas-media.asp -e "/CIFS-BEGIN/,/CIFS-END/d"
	sed -i $(INSTALLDIR)/www/nas-bittorrent.asp -e "/CIFS-BEGIN/,/CIFS-END/d"
	sed -i $(INSTALLDIR)/www/isup.jsx -e "/CIFS-BEGIN/,/CIFS-END/d"
endif

# Only include the JFFS pages if JFFS is configured in. Distinguish JFFS2 and BRCMNAND.
ifneq ($(TCONFIG_JFFS2),y)
	rm -f $(INSTALLDIR)/www/admin-jffs2.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/JFFS2-BEGIN/,/JFFS2-END/d"
	sed -i $(INSTALLDIR)/www/admin-bwm.asp -e "/JFFS2-BEGIN/,/JFFS2-END/d"
	sed -i $(INSTALLDIR)/www/admin-iptraffic.asp -e "/JFFS2-BEGIN/,/JFFS2-END/d"
	sed -i $(INSTALLDIR)/www/admin-stats.js -e "/JFFS2-BEGIN/,/JFFS2-END/d"
	sed -i $(INSTALLDIR)/www/admin-upgrade.asp -e "/JFFS2-BEGIN/,/JFFS2-END/d"
	sed -i $(INSTALLDIR)/www/admin-access.asp -e "/JFFS2-BEGIN/,/JFFS2-END/d"
	sed -i $(INSTALLDIR)/www/nas-media.asp -e "/JFFS2-BEGIN/,/JFFS2-END/d"
	sed -i $(INSTALLDIR)/www/nas-bittorrent.asp -e "/JFFS2-BEGIN/,/JFFS2-END/d"
else
 ifeq ($(TCONFIG_BRCM_NAND_JFFS2),y)
	sed -i $(INSTALLDIR)/www/admin-jffs2.asp -e "/JFFS2-BEGIN/,/JFFS2-END/d"
	sed -i $(INSTALLDIR)/www/nas-bittorrent.asp -e "/JFFS2-BEGIN/,/JFFS2-END/d"
	sed -i $(INSTALLDIR)/www/isup.jsx -e "/JFFS2-BEGIN/,/JFFS2-END/d"
 else
	sed -i $(INSTALLDIR)/www/admin-jffs2.asp -e "/JFFS2NAND-BEGIN/,/JFFS2NAND-END/d"
	sed -i $(INSTALLDIR)/www/nas-bittorrent.asp -e "/JFFS2NAND-BEGIN/,/JFFS2NAND-END/d"
	sed -i $(INSTALLDIR)/www/isup.jsx -e "/JFFS2NAND-BEGIN/,/JFFS2NAND-END/d"
 endif
endif

# Only include the Zebra options if Zebra is configured in.
ifneq ($(TCONFIG_ZEBRA),y)
	sed -i $(INSTALLDIR)/www/advanced-routing.asp -e "/ZEBRA-BEGIN/,/ZEBRA-END/d"
endif

# Only include EMF options if EMF is configured in.
ifneq ($(TCONFIG_EMF),y)
	sed -i $(INSTALLDIR)/www/advanced-firewall.asp -e "/EMF-BEGIN/,/EMF-END/d"
	sed -i $(INSTALLDIR)/www/advanced-wireless.asp -e "/EMF-BEGIN/,/EMF-END/d"
endif

# Only include the Full Cone NAT target option if FULLCONENAT is configured in.
ifneq ($(TCONFIG_FULLCONENAT),y)
	sed -i $(INSTALLDIR)/www/advanced-firewall.asp -e "/FULLCONENAT-BEGIN/,/FULLCONENAT-END/d"
else
	sed -i $(INSTALLDIR)/www/advanced-firewall.asp -e "/FULLCONENAT-NO-BEGIN/,/FULLCONENAT-NO-END/d"
endif

# Only include NTFS settings if NTFS support is configured in.
ifneq ($(TCONFIG_NTFS),y)
	sed -i $(INSTALLDIR)/www/nas-usb.asp -e "/NTFS-BEGIN/,/NTFS-END/d"
endif

# Only include Paragon NTFS settings if Paragon is configured in.
ifneq ($(TCONFIG_UFSDA),y)
 ifneq ($(TCONFIG_UFSD),y)
	sed -i $(INSTALLDIR)/www/nas-usb.asp -e "/PARAGON-BEGIN/,/PARAGON-END/d"
 endif
endif

# Only include Tuxera NTFS settings if Tuxera is configured in.
ifneq ($(TCONFIG_TUXERA),y)
	sed -i $(INSTALLDIR)/www/nas-usb.asp -e "/TUXERA-BEGIN/,/TUXERA-END/d"
endif

# Only include Tuxera HFS settings if Tuxera HFS is configured in.
ifneq ($(TCONFIG_TUX_HFS),y)
	sed -i $(INSTALLDIR)/www/nas-usb.asp -e "/TUXERAHFS-BEGIN/,/TUXERAHFS-END/d"
endif

# Only include sd/mmc card support if MICROSD is configured in.
ifneq ($(TCONFIG_MICROSD),y)
	sed -i $(INSTALLDIR)/www/nas-usb.asp -e "/MICROSD-BEGIN/,/MICROSD-END/d"
endif

# Only include the FTP pages if FTP Server is configured in.
ifneq ($(TCONFIG_FTP),y)
	rm -f $(INSTALLDIR)/www/nas-ftp.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/FTP-BEGIN/,/FTP-END/d"
	sed -i $(INSTALLDIR)/www/isup.jsx -e "/FTP-BEGIN/,/FTP-END/d"
	sed -i $(INSTALLDIR)/www/isup.js -e "/FTP-BEGIN/,/FTP-END/d"
endif

# Only include the Samba pages if Samba is configured in.
ifneq ($(TCONFIG_SAMBASRV),y)
	rm -f $(INSTALLDIR)/www/nas-samba.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/SAMBA-BEGIN/,/SAMBA-END/d"
	sed -i $(INSTALLDIR)/www/isup.jsx -e "/SAMBA-BEGIN/,/SAMBA-END/d"
endif

# Only include the Media Server pages if Media Server is configured in.
ifneq ($(TCONFIG_MEDIA_SERVER),y)
	rm -f $(INSTALLDIR)/www/nas-media.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/MEDIA-SRV-BEGIN/,/MEDIA-SRV-END/d"
	sed -i $(INSTALLDIR)/www/isup.jsx -e "/MEDIA-SRV-BEGIN/,/MEDIA-SRV-END/d"
endif

# Only include Captive Portal menu option and pages when configured.
ifneq ($(TCONFIG_NOCAT),y)
	rm -f $(INSTALLDIR)/www/splashd.asp
	rm -f $(INSTALLDIR)/www/splash.html
	rm -f $(INSTALLDIR)/www/style.css
	sed -i $(INSTALLDIR)/www/tomato.js -e "/NOCAT-BEGIN/,/NOCAT-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/NOCAT-BEGIN/,/NOCAT-END/d"
endif

# Only include UPnP IGD and PCP when configured.
ifneq ($(TCONFIG_UPNP),y)
	rm -f $(INSTALLDIR)/www/forward-upnp.asp $(INSTALLDIR)/www/upnp.jsx
	sed -i $(INSTALLDIR)/www/tomato.js -e "/UPNP-BEGIN/,/UPNP-END/d"
endif

# Only include DMZ forwarding when configured.
ifneq ($(TCONFIG_DMZ),y)
	rm -f $(INSTALLDIR)/www/forward-dmz.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/\['DMZ',[[:space:]]*'dmz\.asp'\],/d"
else
 ifneq ($(TCONFIG_DMZMAC),y)
	sed -i $(INSTALLDIR)/www/forward-dmz.asp \
		-e "/DMZMAC-BEGIN/,/DMZMAC-END/d" \
		-e "/DMZMAC-NO-BEGIN/d" \
		-e "/DMZMAC-NO-END/d"
 else
	sed -i $(INSTALLDIR)/www/forward-dmz.asp \
		-e "/DMZMAC-NO-BEGIN/,/DMZMAC-NO-END/d" \
		-e "/DMZMAC-BEGIN/d" \
		-e "/DMZMAC-END/d"
 endif
endif

# Bandwidth quotas: the pages need the xt_bandwidth counters, which are only
# reachable when the gargoyle-quotas package supplied libiptbwctl to httpd.
ifneq ($(TCONFIG_QUOTAS),y)
	rm -f $(INSTALLDIR)/www/quota-settings.asp
	rm -f $(INSTALLDIR)/www/quota-usage.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/QUOTAS-BEGIN/,/QUOTAS-END/d"
	sed -i $(INSTALLDIR)/www/admin-access.asp -e "/QUOTAS-BEGIN/,/QUOTAS-END/d"
	sed -i $(INSTALLDIR)/www/at.css -e "/QUOTAS-BEGIN/,/QUOTAS-END/d"
endif

# only add php-fpm part for ARM routers
ifneq ($(TCONFIG_BCMARM),y)
	sed -i $(INSTALLDIR)/www/web-nginx.asp -e "/BCMARM-BEGIN/,/BCMARM-END/d"
endif

# Clean up NGinX files if not needed
ifneq ($(TCONFIG_NGINX),y)
	rm -f $(INSTALLDIR)/www/web-nginx.asp
	rm -f $(INSTALLDIR)/www/web-mysql.asp
	rm -f $(INSTALLDIR)/www/index.html
	rm -f $(INSTALLDIR)/www/phpinfo.php
	rm -f $(INSTALLDIR)/www/adminer.php
	sed -i $(INSTALLDIR)/www/tomato.js -e "/NGINX-BEGIN/,/NGINX-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/NGINX-BEGIN/,/NGINX-END/d"
	sed -i $(INSTALLDIR)/www/isup.jsx -e "/NGINX-BEGIN/,/NGINX-END/d"
endif

# Only include HFS/HFS+ option and pages when configured.
ifneq ($(TCONFIG_HFS),y)
	sed -i $(INSTALLDIR)/www/nas-usb.asp -e "/HFS-BEGIN/,/HFS-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/HFS-BEGIN/,/HFS-END/d"
endif

# Only include ZFS option if is compiled in
ifneq ($(TCONFIG_ZFS),y)
	sed -i $(INSTALLDIR)/www/nas-usb.asp -e "/ZFS-BEGIN/,/ZFS-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/ZFS-BEGIN/,/ZFS-END/d"
endif

# only add for RT-N+ routers
ifeq ($(TCONFIG_RTNPLUS),)
	sed -i $(INSTALLDIR)/www/status-overview.asp -e "/RTNPLUS-BEGIN/,/RTNPLUS-END/d"
	sed -i $(INSTALLDIR)/www/basic-ipv6.asp -e "/RTNPLUS-BEGIN/,/RTNPLUS-END/d"
	sed -i $(INSTALLDIR)/www/basic-network.asp -e "/RTNPLUS-BEGIN/,/RTNPLUS-END/d"
	sed -i $(INSTALLDIR)/www/advanced-wlanvifs.asp -e "/RTNPLUS-BEGIN/,/RTNPLUS-END/d"
	sed -i $(INSTALLDIR)/www/advanced-wireless.asp -e "/RTNPLUS-BEGIN/,/RTNPLUS-END/d"
else
	sed -i $(INSTALLDIR)/www/basic-network.asp -e "/RTNPLUS-NO-BEGIN/,/RTNPLUS-NO-END/d"
	sed -i $(INSTALLDIR)/www/advanced-wlanvifs.asp -e "/RTNPLUS-NO-BEGIN/,/RTNPLUS-NO-END/d"
	sed -i $(INSTALLDIR)/www/advanced-wireless.asp -e "/RTNPLUS-NO-BEGIN/,/RTNPLUS-NO-END/d"
endif

# Only include IPv6 options if IPv6 is configured in.
ifneq ($(TCONFIG_IPV6),y)
	cd $(INSTALLDIR)/www && \
	for F in $(wildcard *.asp *.js *.jsx); do \
		[ -f $(INSTALLDIR)/www/$$F ] && sed -i $$F \
		-e "/IPV6-BEGIN/,/IPV6-END/d" \
		|| true; \
	done
	rm -f $(INSTALLDIR)/www/basic-ipv6.asp
endif

# Only include the Transmission binary path select if Transmission binaries is configured in.
# Also only then (when libcurl is included), let to choose curl as a connection checker.
ifneq ($(TCONFIG_BBT),y)
	sed -i $(INSTALLDIR)/www/nas-bittorrent.asp -e "/BBT-BEGIN/,/BBT-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/BBT-BEGIN/,/BBT-END/d"
	sed -i $(INSTALLDIR)/www/basic-network.asp -e "/BBT-BEGIN/,/BBT-END/d"
endif

# Only include the Transmission pages if Transmission is configured in.
ifneq ($(TCONFIG_BT),y)
	rm -f $(INSTALLDIR)/www/nas-bittorrent.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/BT-BEGIN/,/BT-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/BT-BEGIN/,/BT-END/d"
	sed -i $(INSTALLDIR)/www/isup.jsx -e "/BT-BEGIN/,/BT-END/d"
endif

# Only include the UPS pages if apcupsd is configured in.
ifneq ($(TCONFIG_UPS),y)
	rm -f $(INSTALLDIR)/www/nas-ups.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/UPS-BEGIN/,/UPS-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/UPS-BEGIN/,/UPS-END/d"
	sed -i $(INSTALLDIR)/www/nas-usb.asp -e "/UPS-BEGIN/,/UPS-END/d"
endif

# Only include the TOR pages if tor project is configured in.
ifneq ($(TCONFIG_TOR),y)
	rm -f $(INSTALLDIR)/www/advanced-tor.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/TOR-BEGIN/,/TOR-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/TOR-BEGIN/,/TOR-END/d"
	sed -i $(INSTALLDIR)/www/advanced-dhcpdns.asp -e "/TOR-BEGIN/,/TOR-END/d"
	sed -i $(INSTALLDIR)/www/isup.jsx -e "/TOR-BEGIN/,/TOR-END/d"
endif

# Only include the USBAP warning if needed.
ifneq ($(TCONFIG_USBAP),y)
	sed -i $(INSTALLDIR)/www/admin-upgrade.asp -e "/USBAP-BEGIN/,/USBAP-END/d"
endif

# Only include the USB and NAS pages if USB Support is configured in.
ifneq ($(TCONFIG_USB),y)
	rm -f $(INSTALLDIR)/www/nas-*.*
	rm -f $(INSTALLDIR)/www/wwan_parser.js
	rm -f $(INSTALLDIR)/www/wwan-sms.asp
	sed -i $(INSTALLDIR)/www/tomato.css -e "/USB-BEGIN/,/USB-END/d"
	sed -i $(INSTALLDIR)/www/tomato.js -e "/USB-BEGIN/,/USB-END/d"
	sed -i $(INSTALLDIR)/www/admin-buttons.asp -e "/USB-BEGIN/,/USB-END/d"
	sed -i $(INSTALLDIR)/www/admin-access.asp -e "/USB-BEGIN/,/USB-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/USB-BEGIN/,/USB-END/d"
	sed -i $(INSTALLDIR)/www/basic-network.asp -e "/USB-BEGIN/,/USB-END/d"
	sed -i $(INSTALLDIR)/www/status-devices.asp -e "/USB-BEGIN/,/USB-END/d"
endif

# ...And also don't include them if we have router with wl_high module but without USB support
ifeq ($(TCONFIG_REMOVE_USBAPP),y)
	rm -f $(INSTALLDIR)/www/nas-*.*
	rm -f $(INSTALLDIR)/www/wwan_parser.js
	rm -f $(INSTALLDIR)/www/wwan-sms.asp
	sed -i $(INSTALLDIR)/www/tomato.css -e "/USB-BEGIN/,/USB-END/d"
	sed -i $(INSTALLDIR)/www/tomato.js -e "/USB-BEGIN/,/USB-END/d"
	sed -i $(INSTALLDIR)/www/admin-buttons.asp -e "/USB-BEGIN/,/USB-END/d"
	sed -i $(INSTALLDIR)/www/admin-access.asp -e "/USB-BEGIN/,/USB-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/USB-BEGIN/,/USB-END/d"
	sed -i $(INSTALLDIR)/www/basic-network.asp -e "/USB-BEGIN/,/USB-END/d"
	sed -i $(INSTALLDIR)/www/status-devices.asp -e "/USB-BEGIN/,/USB-END/d"
endif

# Only include the CTF configuration if CTF is configured in.
ifneq ($(TCONFIG_CTF),y)
	sed -i $(INSTALLDIR)/www/advanced-misc.asp -e "/CTF-BEGIN/,/CTF-END/d"
	sed -i $(INSTALLDIR)/www/bwlimit.asp -e "/CTF-BEGIN/,/CTF-END/d"
	sed -i $(INSTALLDIR)/www/qos-settings.asp -e "/CTF-BEGIN/,/CTF-END/d"
endif

# Only include the Broadcom FastNAT configuration if BCMNAT is configured in and not in RT-AC branch.
ifneq ($(TCONFIG_BCMNAT),y)
	sed -i $(INSTALLDIR)/www/advanced-misc.asp -e "/BCMNAT-BEGIN/,/BCMNAT-END/d"
	sed -i $(INSTALLDIR)/www/bwlimit.asp -e "/BCMNAT-BEGIN/,/BCMNAT-END/d"
	sed -i $(INSTALLDIR)/www/qos-settings.asp -e "/BCMNAT-BEGIN/,/BCMNAT-END/d"
	sed -i $(INSTALLDIR)/www/restrict.asp -e "/BCMNAT-BEGIN/,/BCMNAT-END/d"
endif
ifneq ($(TCONFIG_BCMARM),y)
 ifeq ($(CONFIG_BCMWL6),y)
	sed -i $(INSTALLDIR)/www/advanced-misc.asp -e "/BCMNAT-BEGIN/,/BCMNAT-END/d"
	sed -i $(INSTALLDIR)/www/bwlimit.asp -e "/BCMNAT-BEGIN/,/BCMNAT-END/d"
	sed -i $(INSTALLDIR)/www/qos-settings.asp -e "/BCMNAT-BEGIN/,/BCMNAT-END/d"
	sed -i $(INSTALLDIR)/www/restrict.asp -e "/BCMNAT-BEGIN/,/BCMNAT-END/d"
 endif
endif

# Only for RT-N+ (enable SDK6 country code + rev selection also for newer SDK5 wl driver 5.100.x and up)
ifeq ($(TCONFIG_RTNPLUS),)
	sed -i $(INSTALLDIR)/www/advanced-wireless.asp -e "/BCMWL6-BEGIN/,/BCMWL6-END/d"
endif

# Remove for BCMWL6 SDK and up
ifeq ($(CONFIG_BCMWL6),y)
	sed -i $(INSTALLDIR)/www/advanced-wireless.asp -e "/BCMWL6-NO-BEGIN/,/BCMWL6-NO-END/d"
	sed -i $(INSTALLDIR)/www/advanced-wlanvifs.asp -e "/BCMWL6-NO-BEGIN/,/BCMWL6-NO-END/d"
else
# Remove for RT and RT-N
	sed -i $(INSTALLDIR)/www/basic-network.asp -e "/BCMWL6-BEGIN/,/BCMWL6-END/d"
	sed -i $(INSTALLDIR)/www/advanced-wlanvifs.asp -e "/BCMWL6-BEGIN/,/BCMWL6-END/d"
	sed -i $(INSTALLDIR)/www/status-overview.asp -e "/BCMWL6-BEGIN/,/BCMWL6-END/d"
endif

ifneq ($(TCONFIG_BCM714),y)
	sed -i $(INSTALLDIR)/www/advanced-wireless.asp -e "/BCMWL714-BEGIN/,/BCMWL714-END/d"
	sed -i $(INSTALLDIR)/www/admin-debug.asp -e "/BCMWL714-BEGIN/,/BCMWL714-END/d"
endif

# Only include the wireless band steering option if is compiled in
ifneq ($(TCONFIG_BCMBSD),y)
	sed -i $(INSTALLDIR)/www/basic-network.asp -e "/BSD-BEGIN/,/BSD-END/d"
endif

# Only include the roaming assistant option if is compiled in
ifneq ($(TCONFIG_ROAM),y)
	sed -i $(INSTALLDIR)/www/advanced-wireless.asp -e "/ROAM-BEGIN/,/ROAM-END/d"
endif

# Only include AC stuff if needed
ifeq ($(TCONFIG_RTNPLUS),)
	sed -i $(INSTALLDIR)/www/wireless.js -e "/RTNPLUS-BEGIN/,/RTNPLUS-END/d"
endif

# Add "beta" tag if needed
ifeq ($(TOMATO_EXPERIMENTAL),1)
	cd $(INSTALLDIR)/www && \
	for F in $(wildcard *.asp); do \
		sed -e "s,<div class=\"title\"><a href=\"/\">Tomato64</a></div>,<div class=\"title\"><a href=\"/\">Tomato64 <small class=\"betaver\"><i>(beta)</i></small></a></div>," $$F > $$F.tmp; \
		mv $$F.tmp $$F; \
	done
endif

# Only include the vpn pages if OpenVPN is compiled in
# Remove AES ciphers from the GUI if openssl doesn't have an AES directory
ifeq ($(TCONFIG_OPENVPN),y)
	test -d ../$(OPENSSLDIR)/crypto/aes || sed -i $(INSTALLDIR)/www/vpn.js -e "/AES-BEGIN/,/AES-END/d"
	# remove tags
	sed -i $(INSTALLDIR)/www/tomato.js -e "/VPN-BEGIN/d" -e "/VPN-END/d"
	sed -i $(INSTALLDIR)/www/admin-access.asp -e "/VPN-BEGIN/d" -e "/VPN-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/VPN-BEGIN/d" -e "/VPN-END/d"
else
	rm -f $(INSTALLDIR)/www/vpn-server.asp
	rm -f $(INSTALLDIR)/www/vpn-client.asp
	rm -f $(INSTALLDIR)/www/vpn.js
	sed -i $(INSTALLDIR)/www/tomato.css -e "/OPENVPN-BEGIN/,/OPENVPN-END/d"
	sed -i $(INSTALLDIR)/www/tomato.js -e "/OPENVPN-BEGIN/,/OPENVPN-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/OPENVPN-BEGIN/,/OPENVPN-END/d"
	sed -i $(INSTALLDIR)/www/advanced-dhcpdns.asp -e "/OPENVPN-BEGIN/,/OPENVPN-END/d"
	sed -i $(INSTALLDIR)/www/isup.jsx -e "/OPENVPN-BEGIN/,/OPENVPN-END/d"
endif

# Only include the PPTPD pages if PPTPD is compiled in
ifeq ($(TCONFIG_PPTPD),y)
	# remove tags
	sed -i $(INSTALLDIR)/www/tomato.js -e "/VPN-BEGIN/d" -e "/VPN-END/d"
	sed -i $(INSTALLDIR)/www/admin-access.asp -e "/VPN-BEGIN/d" -e "/VPN-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/VPN-BEGIN/d" -e "/VPN-END/d"
else
	rm -f $(INSTALLDIR)/www/vpn-pptp-server.asp
	rm -f $(INSTALLDIR)/www/vpn-pptp-online.asp
	rm -f $(INSTALLDIR)/www/vpn-pptp.asp
	sed -i $(INSTALLDIR)/www/tomato.css -e "/PPTPD-BEGIN/,/PPTPD-END/d"
	sed -i $(INSTALLDIR)/www/tomato.js -e "/PPTPD-BEGIN/,/PPTPD-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/PPTPD-BEGIN/,/PPTPD-END/d"
	sed -i $(INSTALLDIR)/www/advanced-dhcpdns.asp -e "/PPTPD-BEGIN/,/PPTPD-END/d"
	sed -i $(INSTALLDIR)/www/isup.jsx -e "/PPTPD-BEGIN/,/PPTPD-END/d"
	sed -i $(INSTALLDIR)/www/isup.js -e "/PPTPD-BEGIN/,/PPTPD-END/d"
endif

# Only include the nfs pages if NFS is compiled in
ifneq ($(TCONFIG_NFS),y)
	rm -f $(INSTALLDIR)/www/admin-nfs.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/NFS-BEGIN/,/NFS-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/NFS-BEGIN/,/NFS-END/d"
endif

# Only include the snmp pages if SNMP is compiled in
ifneq ($(TCONFIG_SNMP),y)
	rm -f $(INSTALLDIR)/www/admin-snmp.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/SNMP-BEGIN/,/SNMP-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/SNMP-BEGIN/,/SNMP-END/d"
endif

# Only include the mmc pages if SDHC is compiled in
ifneq ($(TCONFIG_SDHC),y)
	rm -f $(INSTALLDIR)/www/admin-sdhc.asp || true
	sed -i $(INSTALLDIR)/www/tomato.js -e "/SDHC-BEGIN/,/SDHC-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/SDHC-BEGIN/,/SDHC-END/d"
endif

# Only include the dnssec option if is compiled in
ifneq ($(TCONFIG_DNSSEC),y)
	sed -i $(INSTALLDIR)/www/advanced-dhcpdns.asp -e "/DNSSEC-BEGIN/,/DNSSEC-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/DNSSEC-BEGIN/,/DNSSEC-END/d"
endif

# Only include the Tinc page if it is compiled in
ifeq ($(TCONFIG_TINC),y)
	# remove tags
	sed -i $(INSTALLDIR)/www/tomato.js -e "/VPN-BEGIN/d" -e "/VPN-END/d"
	sed -i $(INSTALLDIR)/www/admin-access.asp -e "/VPN-BEGIN/d" -e "/VPN-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/VPN-BEGIN/d" -e "/VPN-END/d"
else
	rm -f $(INSTALLDIR)/www/vpn-tinc.asp
	sed -i $(INSTALLDIR)/www/tomato.css -e "/TINC-BEGIN/,/TINC-END/d"
	sed -i $(INSTALLDIR)/www/tomato.js -e "/TINC-BEGIN/,/TINC-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/TINC-BEGIN/,/TINC-END/d"
	sed -i $(INSTALLDIR)/www/isup.jsx -e "/TINC-BEGIN/,/TINC-END/d"
endif

# Only include the dnscrypt option if is compiled in
ifneq ($(TCONFIG_DNSCRYPT),y)
	sed -i $(INSTALLDIR)/www/advanced-dhcpdns.asp $(INSTALLDIR)/www/tomato.js -e "/DNSCRYPT-BEGIN/,/DNSCRYPT-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/DNSCRYPT-BEGIN/,/DNSCRYPT-END/d"
endif

# Only include Control D settings if ctrld is compiled in
ifneq ($(TCONFIG_CTRLD),y)
	sed -i $(INSTALLDIR)/www/advanced-dhcpdns.asp $(INSTALLDIR)/www/tomato.js -e "/CTRLD-BEGIN/,/CTRLD-END/d"
endif

# Only include the stubby option if is compiled in
ifneq ($(TCONFIG_STUBBY),y)
	sed -i $(INSTALLDIR)/www/advanced-dhcpdns.asp $(INSTALLDIR)/www/tomato.css -e "/STUBBY-BEGIN/,/STUBBY-END/d"
endif

ifeq ($(filter y,$(TCONFIG_DNSCRYPT) $(TCONFIG_STUBBY) $(TCONFIG_CTRLD)),)
	sed -i $(INSTALLDIR)/www/advanced-dhcpdns.asp $(INSTALLDIR)/www/basic-ddns.asp $(INSTALLDIR)/www/status-overview.asp $(INSTALLDIR)/www/tomato.js -e "/ENCRYPTEDDNS-BEGIN/,/ENCRYPTEDDNS-END/d"
endif

# Only include the dnssec/stubby (common part) option if one of them is compiled in
ifeq ($(TCONFIG_STUBBY)$(TCONFIG_DNSSEC),)
	sed -i $(INSTALLDIR)/www/advanced-dhcpdns.asp -e "/STORSEC-BEGIN/,/STORSEC-END/d"
endif

# Only include the Iperf page if it is compiled in
ifneq ($(TCONFIG_IPERF),y)
	rm -f $(INSTALLDIR)/www/tools-iperf.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/IPERF-BEGIN/,/IPERF-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/IPERF-BEGIN/,/IPERF-END/d"
endif

# Only include the advanced Ping page if it is configured in
ifeq ($(TCONFIG_ADVPING),y)
	mv $(INSTALLDIR)/www/tools-ping-v2.asp $(INSTALLDIR)/www/tools-ping.asp || true
else
	rm -f $(INSTALLDIR)/www/tools-ping-v2.asp
	sed -i $(INSTALLDIR)/www/tomato.css -e "/ADVPING-BEGIN/,/ADVPING-END/d"
endif

# Only include Adblock if it is configured in
ifeq ($(TCONFIG_ADBLOCK),y)
# Only include Adblock v2 if it is required (not for MIPS R1)
 ifeq ($(or $(TCONFIG_BCMARM),$(TCONFIG_MIPSR2)),y)
	rm -f $(INSTALLDIR)/www/advanced-adblock-v1.asp
	mv $(INSTALLDIR)/www/advanced-adblock-v2.asp $(INSTALLDIR)/www/advanced-adblock.asp || true
 else
	rm -f $(INSTALLDIR)/www/advanced-adblock-v2.asp
	mv $(INSTALLDIR)/www/advanced-adblock-v1.asp $(INSTALLDIR)/www/advanced-adblock.asp || true
 endif
else
	rm -f $(INSTALLDIR)/www/advanced-adblock-v1.asp
	rm -f $(INSTALLDIR)/www/advanced-adblock-v2.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/ADBLOCK-BEGIN/,/ADBLOCK-END/d"
endif

# Only include the https option if it is compiled in
ifneq ($(TCONFIG_HTTPS),y)
	sed -i $(INSTALLDIR)/www/tomato.js -e "/HTTPS-BEGIN/,/HTTPS-END/d" -e "/OUI-BEGIN/,/OUI-END/d"
	sed -i $(INSTALLDIR)/www/status-devices.asp -e "/OUI-BEGIN/,/OUI-END/d"
	sed -i $(INSTALLDIR)/www/tools-survey.asp -e "/OUI-BEGIN/,/OUI-END/d"
	sed -i $(INSTALLDIR)/www/admin-access.asp -e "/HTTPS-BEGIN/,/HTTPS-END/d"
# depends on USB and NAS pages - only if USB Support is configured in
 ifeq ($(TCONFIG_USB),y)
  ifeq ($(TCONFIG_FTP),y)
	sed -i $(INSTALLDIR)/www/nas-ftp.asp -e "/HTTPS-BEGIN/,/HTTPS-END/d"
  endif
 endif
endif

# Only include the TLS keys generator option and algo if it is compiled in
ifeq ($(TCONFIG_OPENVPN),y)
 ifneq ($(TCONFIG_KEYGEN),y)
	sed -i $(INSTALLDIR)/www/vpn-server.asp -e "/KEYGEN-BEGIN/,/KEYGEN-END/d"
	sed -i $(INSTALLDIR)/www/vpn.js -e "/KEYGEN-BEGIN/,/KEYGEN-END/d"
 endif
endif

# Only include the Termlib based tools-shell-legacy.asp option if it is compiled in
ifneq ($(TCONFIG_TERMLIB),y)
	rm -f $(INSTALLDIR)/www/termlib_min.js
	sed -i $(INSTALLDIR)/www/tools-shell-legacy.asp -e "/TERMLIB-BEGIN/,/TERMLIB-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/TERMLIB-BEGIN/,/TERMLIB-END/d"
else
	sed -i $(INSTALLDIR)/www/tools-shell-legacy.asp -e "/TERMLIB0-BEGIN/,/TERMLIB0-END/d"
endif

# Only include more info on about.asp page if size opt is not required
ifeq ($(TCONFIG_OPTIMIZE_SIZE),y)
	sed -i $(INSTALLDIR)/www/about.asp -e "/OPTSIZE-BEGIN/,/OPTSIZE-END/d"
endif

# Only include LZ4 compression option/TLS server support if normal and 2.5+ OpenVPN is build
ifeq ($(TCONFIG_OPENVPN),y)
 ifeq ($(TCONFIG_OPTIMIZE_SIZE_MORE),y)
	sed -i $(INSTALLDIR)/www/vpn-client.asp -e "/SIZEOPTMORE-BEGIN/,/SIZEOPTMORE-END/d"
	sed -i $(INSTALLDIR)/www/vpn-server.asp -e "/SIZEOPTMORE-BEGIN/,/SIZEOPTMORE-END/d"
 else
	sed -i $(INSTALLDIR)/www/vpn-server.asp -e "/SIZEOPTMORE-NO-BEGIN/,/SIZEOPTMORE-NO-END/d"
 endif
endif

# Only include "Remote Forwarding" if special size optimization is not required / basic-network: remove PPPoE single line MLPPP
ifeq ($(TCONFIG_OPTIMIZE_SIZE_MORE),y)
	sed -i $(INSTALLDIR)/www/admin-access.asp -e "/SIZEOPTMORE-BEGIN/,/SIZEOPTMORE-END/d"
	sed -i $(INSTALLDIR)/www/basic-network.asp -e "/SIZEOPTMORE-BEGIN/,/SIZEOPTMORE-END/d"
endif

# Only include Advanced Themes stuff if it is required
ifneq ($(TCONFIG_ADVTHEMES),y)
	rm -f $(INSTALLDIR)/www/resize-charts.js
	rm -f $(INSTALLDIR)/www/at.css
	rm -f $(INSTALLDIR)/www/at-blue.css
	rm -f $(INSTALLDIR)/www/at-dark.css
	rm -f $(INSTALLDIR)/www/at-green.css
	rm -f $(INSTALLDIR)/www/at-red.css
	sed -i $(INSTALLDIR)/www/admin-access.asp -e "/ADVTHEMES-BEGIN/,/ADVTHEMES-END/d"
	sed -i $(INSTALLDIR)/www/bwm-24.asp -e "/ADVTHEMES-BEGIN/,/ADVTHEMES-END/d"
	sed -i $(INSTALLDIR)/www/bwm-realtime.asp -e "/ADVTHEMES-BEGIN/,/ADVTHEMES-END/d"
	sed -i $(INSTALLDIR)/www/ipt-24.asp -e "/ADVTHEMES-BEGIN/,/ADVTHEMES-END/d"
	sed -i $(INSTALLDIR)/www/ipt-realtime.asp -e "/ADVTHEMES-BEGIN/,/ADVTHEMES-END/d"
	sed -i $(INSTALLDIR)/www/tools-survey.asp -e "/ADVTHEMES-BEGIN/,/ADVTHEMES-END/d"
	sed -i $(INSTALLDIR)/www/bwm-graph.svg -e "/ADVTHEMES-BEGIN/,/ADVTHEMES-END/d"
	sed -i $(INSTALLDIR)/www/ipt-graph.svg -e "/ADVTHEMES-BEGIN/,/ADVTHEMES-END/d"
	sed -i $(INSTALLDIR)/www/qos-graph.svg -e "/ADVTHEMES-BEGIN/,/ADVTHEMES-END/d"
endif

# Only include Discovery helper if it is required
ifneq ($(TCONFIG_BCMARM),y)
 ifneq ($(TCONFIG_MIPSR2),y)
	sed -i $(INSTALLDIR)/www/status-devices.asp -e "/DISCOVERY-BEGIN/,/DISCOVERY-END/d"
 endif
endif

# Only include the mdns option if it is compiled in
ifneq ($(TCONFIG_MDNS),y)
	sed -i $(INSTALLDIR)/www/advanced-dhcpdns.asp -e "/MDNS-BEGIN/,/MDNS-END/d"
endif

# Only include the QR Code page if it is compiled in
ifneq ($(TCONFIG_QRCODE),y)
	rm -f $(INSTALLDIR)/www/tools-qr.asp
 ifneq ($(TCONFIG_WIREGUARD),y)
	rm -f $(INSTALLDIR)/www/html5-qrcode.js
 endif
	rm -f $(INSTALLDIR)/www/qrcode.js
	sed -i $(INSTALLDIR)/www/tomato.js -e "/QRCODE-BEGIN/,/QRCODE-END/d"
	sed -i $(INSTALLDIR)/www/status-overview.asp -e "/QRCODE-BEGIN/,/QRCODE-END/d"
endif

# distinguish version if ARM or MIPS
ifeq ($(TCONFIG_OPENVPN),y)
 ifneq ($(TCONFIG_BCMARM),y)
	sed -i $(INSTALLDIR)/www/isup.jsx -e "/BCMARM-BEGIN/,/BCMARM-END/d"
 else
	sed -i $(INSTALLDIR)/www/isup.jsx -e "/BCMARM-NO-BEGIN/,/BCMARM-NO-END/d"
 endif
endif

# add porthealth and other stuff only on ARM routers
ifneq ($(TCONFIG_BCMARM),y)
	sed -i $(INSTALLDIR)/www/advanced-misc.asp -e "/BCMARM-BEGIN/,/BCMARM-END/d"
	sed -i $(INSTALLDIR)/www/advanced-wlanvifs.asp -e "/BCMARM-BEGIN/,/BCMARM-END/d"
endif

# add a note about WL Survey issue only on ARM routers
ifneq ($(TCONFIG_BCMARM),y)
	sed -i $(INSTALLDIR)/www/tools-survey.asp -e "/BCMARM-BEGIN/,/BCMARM-END/d"
endif

# only include isup.js helper if it is needed
ifeq ($(TCONFIG_FTP)$(TCONFIG_SAMBASRV)$(TCONFIG_MEDIA_SERVER)$(TCONFIG_PPTPD)$(TCONFIG_NGINX)$(TCONFIG_BT)$(TCONFIG_TOR),)
	rm -f $(INSTALLDIR)/www/isup.js
endif

# Only include udpxy/igmpproxy part if needed
ifneq ($(TCONFIG_PROXY),y)
	sed -i $(INSTALLDIR)/www/advanced-firewall.asp -e "/PROXY-BEGIN/,/PROXY-END/d"
endif

# Exclude features not supported Tomato64
ifeq ($(TCONFIG_TOMATO64),y)

ifeq ($(PLATFORM_BCM53XX),y)
	@# shell glob, not $(wildcard): these files are created earlier in this same
	@# recipe, so a make-time expansion would see the tree as it was before.
	for F in $(INSTALLDIR)/www/*.asp $(INSTALLDIR)/www/*.js $(INSTALLDIR)/www/*.jsx $(INSTALLDIR)/www/*.css; do \
		[ -f "$$F" ] && sed -i "$$F" -e "/BCM53XX-NO-BEGIN/,/BCM53XX-NO-END/d" || true; \
	done
else
	for F in $(INSTALLDIR)/www/*.asp $(INSTALLDIR)/www/*.js $(INSTALLDIR)/www/*.jsx $(INSTALLDIR)/www/*.css; do \
		[ -f "$$F" ] && sed -i "$$F" -e "/BCM53XX-BEGIN/,/BCM53XX-END/d" || true; \
	done

	rm -f $(INSTALLDIR)/www/advanced-wireless.asp
	rm -f $(INSTALLDIR)/www/advanced-wlanvifs.asp
	rm -f $(INSTALLDIR)/www/basic-wfilter.asp
endif
	rm -f $(INSTALLDIR)/www/admin-buttons.asp

	sed -i $(INSTALLDIR)/www/tomato.js -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/wireless.js -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/at.css -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/bwm-common.js -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/bwlimit.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/bwm-24.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/tomato.css -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/nas-media.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d" || true
	sed -i $(INSTALLDIR)/www/nas-samba.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d" || true
	sed -i $(INSTALLDIR)/www/nas-usb.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d" || true
	sed -i $(INSTALLDIR)/www/status-data.jsx -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/qos-classify.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/qos-ctrate.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/admin-access.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/admin-config.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/admin-debug.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/admin-iptraffic.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/admin-tomatoanon.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/admin-upgrade.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/advanced-access.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/advanced-ctnf.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/advanced-dhcpdns.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/advanced-firewall.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/advanced-routing.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/advanced-tor.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d" || true
	sed -i $(INSTALLDIR)/www/advanced-vlan.asp -e "/TOMATO64-SKIP-BEGIN/,/TOMATO64-SKIP-END/d"
	sed -i $(INSTALLDIR)/www/basic-network.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/forward-upnp.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/reboot.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/restrict-edit.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/shutdown.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/splashd.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d" || true
	sed -i $(INSTALLDIR)/www/status-devices.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/status-overview.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/vpn-server.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d" || true
	sed -i $(INSTALLDIR)/www/vpn-wireguard.asp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/www/wireless.jsx -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"

	sed -i 's,___HASH___,${HASH},g' $(INSTALLDIR)/www/about.asp
	sed -i 's,___HASH_SHORT___,${HASH_SHORT},g' $(INSTALLDIR)/www/about.asp
else
	sed -i $(INSTALLDIR)/www/tomato.js -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/wireless.js -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/at.css -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/bwm-common.js -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/bwlimit.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/bwm-24.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/nas-media.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d" || true
	sed -i $(INSTALLDIR)/www/nas-samba.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d" || true
	sed -i $(INSTALLDIR)/www/nas-usb.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d" || true
	sed -i $(INSTALLDIR)/www/status-data.jsx -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/advanced-access.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/advanced-ctnf.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/advanced-dhcpdns.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/advanced-firewall.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/advanced-mac.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/advanced-routing.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/advanced-tor.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d" || true
	sed -i $(INSTALLDIR)/www/advanced-vlan.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/admin-access.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/admin-iptraffic.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/admin-tomatoanon.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/admin-upgrade.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/basic-network.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/forward-upnp.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/reboot.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/restrict-edit.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/shutdown.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/splashd.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d" || true
	sed -i $(INSTALLDIR)/www/status-devices.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/status-overview.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/vpn-server.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d" || true
	sed -i $(INSTALLDIR)/www/vpn-wireguard.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/qos-classify.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/qos-ctrate.asp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/www/wireless.jsx -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
endif

ifeq ($(PLATFORM_X86_64),y)
else
	sed -i $(INSTALLDIR)/www/tomato.js -e "/TOMATO64-X86_64-BEGIN/,/TOMATO64-X86_64-END/d"
	sed -i $(INSTALLDIR)/www/admin-upgrade.asp -e "/TOMATO64-X86_64-BEGIN/,/TOMATO64-X86_64-END/d"
	sed -i $(INSTALLDIR)/www/status-overview.asp -e "/TOMATO64-X86_64-BEGIN/,/TOMATO64-X86_64-END/d"
	sed -i $(INSTALLDIR)/www/at.css -e "/TOMATO64-X86_64-BEGIN/,/TOMATO64-X86_64-END/d"
endif

ifeq ($(PLATFORM_ARM64),y)
else
	sed -i $(INSTALLDIR)/www/at.css -e "/TOMATO64-ARM64-BEGIN/,/TOMATO64-ARM64-END/d"
endif

ifeq ($(PLATFORM_WIFI),y)
else
	sed -i $(INSTALLDIR)/www/tomato.js -e "/TOMATO64-WIFI-BEGIN/,/TOMATO64-WIFI-END/d"
	sed -i $(INSTALLDIR)/www/admin-access.asp -e "/TOMATO64-WIFI-BEGIN/,/TOMATO64-WIFI-END/d"
	sed -i $(INSTALLDIR)/www/advanced-firewall.asp -e "/TOMATO64-WIFI-BEGIN/,/TOMATO64-WIFI-END/d"
	sed -i $(INSTALLDIR)/www/status-overview.asp -e "/TOMATO64-WIFI-BEGIN/,/TOMATO64-WIFI-END/d"
endif

# Bridge offloading (bridger): only where the package is built (PLATFORM_HAS_BRIDGER).
ifeq ($(PLATFORM_HAS_BRIDGER),y)
else
	sed -i $(INSTALLDIR)/www/advanced-firewall.asp -e "/TOMATO64-BRIDGER-BEGIN/,/TOMATO64-BRIDGER-END/d"
endif

# Tools > Wireless Monitor (mt7996app): only where the package is built (PLATFORM_HAS_MT7996APP).
ifeq ($(PLATFORM_HAS_MT7996APP),y)
else
	sed -i $(INSTALLDIR)/www/tomato.js -e "/TOMATO64-MT7996APP-BEGIN/,/TOMATO64-MT7996APP-END/d"
	rm -f $(INSTALLDIR)/www/tools-wmonitor.asp
endif

# Advanced > Bonding: only on boards that declare bondable ports (PLATFORM_HAS_BONDING).
ifeq ($(PLATFORM_HAS_BONDING),y)
else
	rm -f $(INSTALLDIR)/www/advanced-bonding.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/TOMATO64-BONDING-BEGIN/,/TOMATO64-BONDING-END/d"
	sed -i $(INSTALLDIR)/www/advanced-vlan.asp -e "/TOMATO64-BONDING-BEGIN/,/TOMATO64-BONDING-END/d"
	sed -i $(INSTALLDIR)/www/status-overview.asp -e "/TOMATO64-BONDING-BEGIN/,/TOMATO64-BONDING-END/d"
endif

# Wireless Ethernet Dispatch: only on MediaTek SoCs with the WED block and a WiFi
# driver that uses it (PLATFORM_HAS_WED). The MT7987 (GL-MT3600BE) has a WED
# block, but neither the kernel's mtk_wed nor mt76 supports it there yet, so it
# is left out.
ifeq ($(PLATFORM_HAS_WED),y)
else
	sed -i $(INSTALLDIR)/www/advanced-firewall.asp -e "/TOMATO64-WED-BEGIN/,/TOMATO64-WED-END/d"
endif

# Docker page: only where Docker is built (TCONFIG_DOCKER, i.e. not on UBI/NAND targets).
ifneq ($(TCONFIG_DOCKER),y)
	rm -f $(INSTALLDIR)/www/docker.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/DOCKER-BEGIN/,/DOCKER-END/d"
else
# One page, one name per tab: the Docker menu links docker-<tab>.asp, and the
# page picks its tab from the name it was loaded as.
	for t in stacks containers access images apps settings; do \
		ln -sf docker.asp $(INSTALLDIR)/www/docker-$$t.asp; \
	done
endif

# Fans page: only on devices that have a controllable fan (PLATFORM_HAS_FAN).
ifeq ($(PLATFORM_HAS_FAN),y)
else
	rm -f $(INSTALLDIR)/www/admin-fans.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/TOMATO64-FAN-BEGIN/,/TOMATO64-FAN-END/d"
endif

# LEDs page: the GL-BE14000 has no LEDs at all, so drop the page and its menu
# entry. Its Screen page takes that place, and goes nowhere else: it is the
# only device with a front panel.
ifeq ($(PLATFORM_BE14000),y)
	rm -f $(INSTALLDIR)/www/admin-leds.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/TOMATO64-BE14000-NO-BEGIN/,/TOMATO64-BE14000-NO-END/d"
else
	rm -f $(INSTALLDIR)/www/admin-screen.asp
	sed -i $(INSTALLDIR)/www/tomato.js -e "/TOMATO64-BE14000-BEGIN/,/TOMATO64-BE14000-END/d"
endif

# Wireless Temperature row: keep only on devices whose WiFi PHYs expose a
# temperature sensor (PLATFORM_HAS_WLTEMP); drop it everywhere else.
ifeq ($(PLATFORM_HAS_WLTEMP),y)
else
	sed -i $(INSTALLDIR)/www/status-overview.asp -e "/TOMATO64-WLTEMP-BEGIN/,/TOMATO64-WLTEMP-END/d"
endif

# Only include TFTP if it is compiled in
ifneq ($(TCONFIG_USB_EXTRAS),y)
	sed -i $(INSTALLDIR)/www/advanced-dhcpdns.asp -e "/TFTP-BEGIN/,/TFTP-END/d"
endif

# Only include wireguard page if it is compiled in
ifeq ($(TCONFIG_WIREGUARD),y)
	# remove tags
	sed -i $(INSTALLDIR)/www/tomato.js -e "/VPN-BEGIN/d" -e "/VPN-END/d"
	sed -i $(INSTALLDIR)/www/admin-access.asp -e "/VPN-BEGIN/d" -e "/VPN-END/d"
	sed -i $(INSTALLDIR)/www/about.asp -e "/VPN-BEGIN/d" -e "/VPN-END/d"
else
	rm -f $(INSTALLDIR)/www/vpn-wireguard.asp
	sed -i $(INSTALLDIR)/www/tomato.css -e "/WIREGUARD-BEGIN/,/WIREGUARD-END/d"
 ifneq ($(TCONFIG_QRCODE),y)
	rm -f $(INSTALLDIR)/www/html5-qrcode.js
	sed -i $(INSTALLDIR)/www/tomato.css -e "/QRCODE-BEGIN/,/QRCODE-END/d"
 endif
#	rm -f $(INSTALLDIR)/www/interfaces-v6.js
	rm -f $(INSTALLDIR)/www/wireguard.js
	sed -i $(INSTALLDIR)/www/tomato.js -e "/WIREGUARD-BEGIN/,/WIREGUARD-END/d"
endif
	# enable when needed
	rm -f $(INSTALLDIR)/www/interfaces-v6.js

# Only include 4 DDNS clients if nvram >= 64KB and optimize size is disabled
ifeq ($(or $(TCONFIG_NVRAM_32K),$(TCONFIG_OPTIMIZE_SIZE)),y)
	sed -i $(INSTALLDIR)/www/basic-ddns.asp -e "/DDNS4CLS-BEGIN/,/DDNS4CLS-END/d"
else
	sed -i $(INSTALLDIR)/www/basic-ddns.asp -e "/DDNS2CLS-BEGIN/,/DDNS2CLS-END/d"
endif

# Add wireless modes based on branch
# Wireless Ethernet Bridge - doesn't work on ARM7
ifeq ($(TCONFIG_BCM7),y)
 ifneq ($(TCONFIG_BCM714),y)
	sed -i $(INSTALLDIR)/www/basic-network.asp -e "/BCMWL7-NO-BEGIN/,/BCMWL7-NO-END/d"	# remove on SDK7
 else
	sed -i $(INSTALLDIR)/www/basic-network.asp -e "/BCMWL7-BEGIN/,/BCMWL7-END/d"		# remove on SDK714
 endif
else
	sed -i $(INSTALLDIR)/www/basic-network.asp -e "/BCMWL7-BEGIN/,/BCMWL7-END/d"		# remove on RT, RT-N, RT-AC, SDK6
endif
# Wireless Client / Wireless Ethernet Bridge - doesn't work on MIPS RT-AC
ifeq ($(CONFIG_BCMWL6),y)
 ifneq ($(CONFIG_BCMWL6A),y)
	sed -i $(INSTALLDIR)/www/basic-network.asp -e "/RTAC-NO-BEGIN/,/RTAC-NO-END/d"		# remove on RT-AC
 else
	sed -i $(INSTALLDIR)/www/basic-network.asp -e "/RTAC-BEGIN/,/RTAC-END/d"		# remove on SDK6, SDK7, SDK714
 endif
else
	sed -i $(INSTALLDIR)/www/basic-network.asp -e "/RTAC-BEGIN/,/RTAC-END/d"		# remove on RT, RT-N
endif

# use "--no-check-certificate" in wget if built without stubby
ifneq ($(TCONFIG_STUBBY),y)
	sed -i $(INSTALLDIR)/www/tomato.js -e "/STUBBY-BEGIN/,/STUBBY-END/d"
else
	sed -i $(INSTALLDIR)/www/tomato.js -e "/STUBBYNO-BEGIN/,/STUBBYNO-END/d"
endif

# clean up
	cd $(INSTALLDIR)/www && \
	for F in $(wildcard *.asp *.js *.jsx *.html *.svg) tomato.css; do \
		[ -f $(INSTALLDIR)/www/$$F ] && sed -i $$F \
		-e "/USB-BEGIN/d"	-e "/USB-END/d" \
		-e "/UPS-BEGIN/d"	-e "/UPS-END/d" \
		-e "/EXTRAS-BEGIN/d"	-e "/EXTRAS-END/d" \
		-e "/NTFS-BEGIN/d"	-e "/NTFS-END/d" \
		-e "/SAMBA-BEGIN/d"	-e "/SAMBA-END/d" \
		-e "/FTP-BEGIN/d"	-e "/FTP-END/d" \
		-e "/MEDIA-SRV-BEGIN/d"	-e "/MEDIA-SRV-END/d" \
		-e "/JFFS2-BEGIN/d"	-e "/JFFS2-END/d" \
		-e "/JFFS2NAND-BEGIN/d"	-e "/JFFS2NAND-END/d" \
		-e "/CIFS-BEGIN/d"	-e "/CIFS-END/d" \
		-e "/ZEBRA-BEGIN/d"	-e "/ZEBRA-END/d" \
		-e "/EMF-BEGIN/d"	-e "/EMF-END/d" \
		-e "/OPENVPN-BEGIN/d"	-e "/OPENVPN-END/d" \
		-e "/AES-BEGIN/d"	-e "/AES-END/d" \
		-e "/PPTPD-BEGIN/d"	-e "/PPTPD-END/d" \
		-e "/VPN-BEGIN/,/VPN-END/d" \
		-e "/IPV6-BEGIN/d"	-e "/IPV6-END/d" \
		-e "/CTF-BEGIN/d"	-e "/CTF-END/d" \
		-e "/BCMNAT-BEGIN/d"	-e "/BCMNAT-END/d" \
		-e "/BCMWL6-BEGIN/d"	-e "/BCMWL6-END/d" \
		-e "/BCMWL6-NO-BEGIN/d"	-e "/BCMWL6-NO-END/d" \
		-e "/BCMWL7-BEGIN/d"	-e "/BCMWL7-END/d" \
		-e "/BCMWL7-NO-BEGIN/d"	-e "/BCMWL7-NO-END/d" \
		-e "/BCMWL714-BEGIN/d"	-e "/BCMWL714-END/d" \
		-e "/BSD-BEGIN/d"	-e "/BSD-END/d" \
		-e "/ROAM-BEGIN/d"	-e "/ROAM-END/d" \
		-e "/BBT-BEGIN/d"	-e "/BBT-END/d" \
		-e "/BT-BEGIN/d"	-e "/BT-END/d" \
		-e "/NFS-BEGIN/d"	-e "/NFS-END/d" \
		-e "/NOCAT-BEGIN/d"	-e "/NOCAT-END/d" \
		-e "/NGINX-BEGIN/d"	-e "/NGINX-END/d" \
		-e "/SNMP-BEGIN/d"	-e "/SNMP-END/d" \
		-e "/SDHC-BEGIN/d"	-e "/SDHC-END/d" \
		-e "/HFS-BEGIN/d"	-e "/HFS-END/d" \
		-e "/ENCRYPTEDDNS-BEGIN/d" -e "/ENCRYPTEDDNS-END/d" \
		-e "/DNSCRYPT-BEGIN/d"	-e "/DNSCRYPT-END/d" \
		-e "/STUBBY-BEGIN/d"	-e "/STUBBY-END/d" \
		-e "/CTRLD-BEGIN/d"	-e "/CTRLD-END/d" \
		-e "/STUBBYNO-BEGIN/d"	-e "/STUBBYNO-END/d" \
		-e "/DNSSEC-BEGIN/d"	-e "/DNSSEC-END/d" \
		-e "/STORSEC-BEGIN/d"	-e "/STORSEC-END/d" \
		-e "/TOR-BEGIN/d"	-e "/TOR-END/d" \
		-e "/MICROSD-BEGIN/d"	-e "/MICROSD-END/d" \
		-e "/TINC-BEGIN/d"	-e "/TINC-END/d" \
		-e "/PARAGON-BEGIN/d"	-e "/PARAGON-END/d" \
		-e "/TUXERA-BEGIN/d"	-e "/TUXERA-END/d" \
		-e "/TUXERAHFS-BEGIN/d"	-e "/TUXERAHFS-END/d" \
		-e "/HTTPS-BEGIN/d"	-e "/HTTPS-END/d" \
		-e "/ADBLOCK-BEGIN/d"	-e "/ADBLOCK-END/d" \
		-e "/OUI-BEGIN/d"	-e "/OUI-END/d" \
		-e "/KEYGEN-BEGIN/d"	-e "/KEYGEN-END/d" \
		-e "/TERMLIB-BEGIN/d"	-e "/TERMLIB-END/d" \
		-e "/TERMLIB0-BEGIN/d"	-e "/TERMLIB0-END/d" \
		-e "/OPTSIZE-BEGIN/d"	-e "/OPTSIZE-END/d" \
		-e "/SIZEOPTMORE-BEGIN/d" -e "/SIZEOPTMORE-END/d" \
		-e "/SIZEOPTMORE-NO-BEGIN/d" -e "/SIZEOPTMORE-NO-END/d" \
		-e "/IPERF-BEGIN/d"	-e "/IPERF-END/d" \
		-e "/ADVPING-BEGIN/d"	-e "/ADVPING-END/d" \
		-e "/ADVTHEMES-BEGIN/d"	-e "/ADVTHEMES-END/d" \
		-e "/DISCOVERY-BEGIN/d"	-e "/DISCOVERY-END/d" \
		-e "/MDNS-BEGIN/d"	-e "/MDNS-END/d" \
		-e "/ZFS-BEGIN/d"	-e "/ZFS-END/d" \
		-e "/QRCODE-BEGIN/d"	-e "/QRCODE-END/d" \
		-e "/BCMARM-BEGIN/d"	-e "/BCMARM-END/d" \
		-e "/BCMARM-NO-BEGIN/d"	-e "/BCMARM-NO-END/d" \
		-e "/RTNPLUS-BEGIN/d"	-e "/RTNPLUS-END/d" \
		-e "/RTNPLUS-NO-BEGIN/d" -e "/RTNPLUS-NO-END/d" \
		-e "/RTAC-BEGIN/d"	-e "/RTAC-END/d" \
		-e "/RTAC-NO-BEGIN/d"	-e "/RTAC-NO-END/d" \
		-e "/PROXY-BEGIN/d"	-e "/PROXY-END/d" \
		-e "/UPNP-BEGIN/d"	-e "/UPNP-END/d" \
		-e "/TFTP-BEGIN/d"	-e "/TFTP-END/d" \
		-e "/WIREGUARD-BEGIN/d"	-e "/WIREGUARD-END/d" \
		-e "/DDNS4CLS-BEGIN/d"	-e "/DDNS4CLS-END/d" \
		-e "/DDNS2CLS-BEGIN/d"	-e "/DDNS2CLS-END/d" \
		-e "/USBAP-BEGIN/d"	-e "/USBAP-END/d" \
		-e "/MIPSR2P-BEGIN/d"	-e "/MIPSR2P-END/d" \
		-e "/MIPSR2P-NO-BEGIN/d" -e "/MIPSR2P-NO-END/d" \
		-e "/L7-BEGIN/d"	-e "/L7-END/d" \
		-e "/L7-NO-BEGIN/d"	-e "/L7-NO-END/d" \
		-e "/TOMATO64-BEGIN/d"	-e "/TOMATO64-END/d" \
		-e "/TOMATO64-REMOVE-BEGIN/d"	-e "/TOMATO64-REMOVE-END/d" \
		-e "/TOMATO64-SKIP-BEGIN/d"	-e "/TOMATO64-SKIP-END/d" \
		-e "/TOMATO64-X86_64-BEGIN/d"	-e "/TOMATO64-X86_64-END/d" \
		-e "/TOMATO64-ARM64-BEGIN/d"	-e "/TOMATO64-ARM64-END/d" \
		-e "/TOMATO64-WIFI-BEGIN/d"	-e "/TOMATO64-WIFI-END/d" \
		-e "/TOMATO64-WLTEMP-BEGIN/d"	-e "/TOMATO64-WLTEMP-END/d" \
		-e "/TOMATO64-FAN-BEGIN/d"	-e "/TOMATO64-FAN-END/d" \
		-e "/TOMATO64-WED-BEGIN/d"		-e "/TOMATO64-WED-END/d" \
		-e "/TOMATO64-BRIDGER-BEGIN/d"	-e "/TOMATO64-BRIDGER-END/d" \
		-e "/TOMATO64-BONDING-BEGIN/d"	-e "/TOMATO64-BONDING-END/d" \
		-e "/TOMATO64-MT7996APP-BEGIN/d"	-e "/TOMATO64-MT7996APP-END/d" \
		-e "/TOMATO64-BE14000-NO-BEGIN/d"	-e "/TOMATO64-BE14000-NO-END/d" \
		-e "/TOMATO64-BE14000-BEGIN/d"		-e "/TOMATO64-BE14000-END/d" \
		-e "/BCM53XX-BEGIN/d"		-e "/BCM53XX-END/d" \
		-e "/BCM53XX-NO-BEGIN/d"	-e "/BCM53XX-NO-END/d" \
		|| true; \
	done

# remove C-style comments from java, asp and css files. All "control" comments have been processed by now.
	for F in $(wildcard *.js *.jsx *.asp *.css); do \
		[ -f $(INSTALLDIR)/www/$$F ] && $(BR2_EXTERNAL_TOMATO64_PATH)/package/www/www/remcoms2.sh $(INSTALLDIR)/www/$$F c || true; \
	done

ifneq ($(TCONFIG_TOMATO64),y)
# use HTML compressor to compress HTML as much as possible
#	cd $(INSTALLDIR)/www && \
#	for F in $(wildcard *.asp); do \
#		[ -s $(INSTALLDIR)/www/$$F ] && { echo $$F; $(TOP)/www/tools/bin/html-minifier $$F --minify-css -o $$F; } || true; \
#	done

# compress JAVASCRIPT files
	cd $(INSTALLDIR)/www && \
	for F in $(wildcard *.js); do \
		[ -s $(INSTALLDIR)/www/$$F ] && { echo $$F; $(TOP)/www/tools/bin/uglifyjs $$F -c -o $$F; } || true; \
	done

# compress CSS files
	cd $(INSTALLDIR)/www && \
	for F in $(wildcard *.css); do \
		[ -s $(INSTALLDIR)/www/$$F ] && { echo $$F; $(TOP)/www/tools/bin/uglifycss $$F --output $$F; } || true; \
	done
endif

#	chmod 0644 $(INSTALLDIR)/www/*
# Only our own top-level files: the glob would also hit the apcupsd subdir and strip its +x, making the CGIs unreachable.
	find $(INSTALLDIR)/www -maxdepth 1 -type f -exec chmod 0644 {} +
