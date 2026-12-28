INSTALLDIR=$(TARGET_DIR)

unexport GIT_DIR

# Seven-character commit ID embedded in MOTD during image creation.
# It may be overridden by the build environment, e.g. GIT_HASH=1234567.
GIT_HASH ?= $(shell hash=$$(git -C "$(CURDIR)" rev-parse --verify HEAD 2>/dev/null); \
	if [ -n "$$hash" ]; then printf '%.7s' "$$hash"; else printf 'unknown'; fi)

all:

install:
	install -d $(INSTALLDIR)/sbin
	install -d $(INSTALLDIR)/usr/sbin
	install -d $(INSTALLDIR)/usr/bin
	install -d $(INSTALLDIR)/lib

ifneq ($(TCONFIG_TOMATO64),y)
# Port health monitor/recover script
ifeq ($(TCONFIG_BCMARM),y)
	install -m 0700 porthealth.sh $(INSTALLDIR)/usr/sbin/porthealth.sh
endif
endif #TOMATO64

ifeq ($(TCONFIG_USB),y)
# Optware perl symlink
	install -d $(INSTALLDIR)/usr/bin
	ln -sf /opt/bin/perl $(INSTALLDIR)/usr/bin/perl

# 3G modem switch script
	install -m 0700 switch3g $(INSTALLDIR)/usr/sbin
# 4G modem switch script
	install -m 0700 switch4g $(INSTALLDIR)/usr/sbin
ifneq ($(TCONFIG_BCMARM),y)
	sed -i $(INSTALLDIR)/usr/sbin/switch4g -e "/BCMARM-BEGIN/,/BCMARM-END/d"
else
	sed -i $(INSTALLDIR)/usr/sbin/switch4g -e "/BCMARMNO-BEGIN/,/BCMARMNO-END/d"
endif
# modem status script
	install -m 0700 wwansignal $(INSTALLDIR)/usr/sbin
# Only include curl part if libcurl is installed.
ifneq ($(TCONFIG_BBT),y)
	sed -i $(INSTALLDIR)/usr/sbin/wwansignal -e "/BBT-BEGIN/,/BBT-END/d"
endif
endif # TCONFIG_USB

# MultiWAN watchdog script
	install -m 0700 mwwatchdog $(INSTALLDIR)/usr/sbin
# Only include curl part if libcurl is installed.
ifneq ($(TCONFIG_BBT),y)
	sed -i $(INSTALLDIR)/usr/sbin/mwwatchdog -e "/BBT-BEGIN/,/BBT-END/d"
endif

# Only add IPv6 support to mwwatchdog if IPv6 is configured in.
ifneq ($(TCONFIG_IPV6),y)
	sed -i $(INSTALLDIR)/usr/sbin/mwwatchdog -e "/IPV6-BEGIN/,/IPV6-END/d"
else
	sed -i $(INSTALLDIR)/usr/sbin/mwwatchdog -e "/IPV6NO-BEGIN/,/IPV6NO-END/d"
endif

# DNSCrypt resolver list updater
ifeq ($(TCONFIG_DNSCRYPT),y)
	install -m 0700 dnscrypt-update.sh $(INSTALLDIR)/usr/sbin
ifneq ($(TCONFIG_STUBBY),y)
	sed -i $(INSTALLDIR)/usr/sbin/dnscrypt-update.sh -e "/STUBBY-BEGIN/,/STUBBY-END/d"
endif
else
	rm -f $(INSTALLDIR)/usr/sbin/dnscrypt-update.sh
endif

# ntp2ip
ifeq ($(or $(TCONFIG_DNSCRYPT),$(TCONFIG_STUBBY)),y)
	install -m 0700 ntp2ip $(INSTALLDIR)/usr/sbin
endif

# TomatoAnon project
	install -m 0700 tomatoanon $(INSTALLDIR)/usr/sbin
ifneq ($(TCONFIG_STUBBY),y)
	sed -i $(INSTALLDIR)/usr/sbin/tomatoanon -e "/STUBBY-BEGIN/,/STUBBY-END/d"
else
	sed -i $(INSTALLDIR)/usr/sbin/tomatoanon -e "/STUBBYNO-BEGIN/,/STUBBYNO-END/d"
endif
ifneq ($(TCONFIG_BCMARM),y)
	sed -i $(INSTALLDIR)/usr/sbin/tomatoanon -e "/BCMARM-BEGIN/,/BCMARM-END/d"
else
	sed -i $(INSTALLDIR)/usr/sbin/tomatoanon -e "/BCMARMNO-BEGIN/,/BCMARMNO-END/d"
endif

# Only include mtu_probe.sh script if it is required (not for MIPS R1)
ifeq ($(or $(TCONFIG_BCMARM),$(TCONFIG_MIPSR2)),y)
	install -m 0700 mtu_probe.sh $(INSTALLDIR)/usr/sbin/mtu_probe.sh
endif

# Adblock
ifeq ($(TCONFIG_ADBLOCK),y)
# Only include Adblock v2 if it is required (not for MIPS R1)
ifeq ($(or $(TCONFIG_BCMARM),$(TCONFIG_MIPSR2)),y)
	install -m 0700 adblock-v2 $(INSTALLDIR)/usr/sbin/adblock
else
	install -m 0700 adblock-v1 $(INSTALLDIR)/usr/sbin/adblock
endif
ifneq ($(TCONFIG_STUBBY),y)
	sed -i $(INSTALLDIR)/usr/sbin/adblock -e "/STUBBY-BEGIN/,/STUBBY-END/d"
else
	sed -i $(INSTALLDIR)/usr/sbin/adblock -e "/STUBBYNO-BEGIN/,/STUBBYNO-END/d"
endif
ifeq ($(TCONFIG_TOMATO64),y)
	sed -i $(INSTALLDIR)/usr/sbin/adblock -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
endif #TOMATO64
endif

# TTB project
ifeq ($(TCONFIG_USB),y)
	install -m 0700 ttb $(INSTALLDIR)/usr/sbin/ttb
else
	install -m 0700 ttb-simple $(INSTALLDIR)/usr/sbin/ttb
endif
ifneq ($(TCONFIG_STUBBY),y)
	sed -i $(INSTALLDIR)/usr/sbin/ttb -e "/STUBBY-BEGIN/,/STUBBY-END/d"
else
	sed -i $(INSTALLDIR)/usr/sbin/ttb -e "/STUBBYNO-BEGIN/,/STUBBYNO-END/d"
endif

# stealthMode
ifneq ($(TCONFIG_BCMARM),y)
ifneq ($(TCONFIG_OPTIMIZE_SIZE_MORE),y)
	install -m 0700 stealthMode $(INSTALLDIR)/usr/sbin
endif
endif

# MOTD
	install -m 0700 mymotd $(INSTALLDIR)/usr/sbin
	sed -i $(INSTALLDIR)/usr/sbin/mymotd -e "s,@GIT_HASH@,$(GIT_HASH),g"
ifneq ($(TCONFIG_BCMARM),y)
	sed -i $(INSTALLDIR)/usr/sbin/mymotd -e "/BCMARM-BEGIN/,/BCMARM-END/d"
else
	sed -i $(INSTALLDIR)/usr/sbin/mymotd -e "/BCMARMNO-BEGIN/,/BCMARMNO-END/d"
endif

# sysinfo-helper
ifeq ($(TCONFIG_BCMARM),y)
	install -m 0700 sysinfo-helper $(INSTALLDIR)/usr/sbin
endif

# Link Aggregation
ifeq ($(TCONFIG_BONDING),y)
	install -m 0700 linkagg $(INSTALLDIR)/usr/sbin
endif

# Web Monitor Backup Script
	install -m 0700 webmon_bkp $(INSTALLDIR)/usr/sbin

# optware/entware install script
ifneq ($(TCONFIG_TOMATO64),y)
ifeq ($(TCONFIG_USB),y)
ifneq ($(TCONFIG_BCMARM),y)
	install -m 0700 optware-install.sh $(INSTALLDIR)/usr/sbin
ifneq ($(TCONFIG_BCMARM),y)
	sed -i $(INSTALLDIR)/usr/sbin/optware-install.sh -e "/BCMARM-BEGIN/,/BCMARM-END/d"
else
	sed -i $(INSTALLDIR)/usr/sbin/optware-install.sh -e "/BCMARMNO-BEGIN/,/BCMARMNO-END/d"
endif
ifneq ($(TCONFIG_STUBBY),y)
	sed -i $(INSTALLDIR)/usr/sbin/optware-install.sh -e "/STUBBY-BEGIN/,/STUBBY-END/d"
else
	sed -i $(INSTALLDIR)/usr/sbin/optware-install.sh -e "/STUBBYNO-BEGIN/,/STUBBYNO-END/d"
endif
endif
ifeq ($(TCONFIG_BCMARM),y)
	install -m 0700 entware-install-ARM.sh $(INSTALLDIR)/usr/sbin/entware-install.sh
else
	install -m 0700 entware-install-MIPS.sh $(INSTALLDIR)/usr/sbin/entware-install.sh
endif
ifneq ($(TCONFIG_STUBBY),y)
	sed -i $(INSTALLDIR)/usr/sbin/entware-install.sh -e "/STUBBY-BEGIN/,/STUBBY-END/d"
else
	sed -i $(INSTALLDIR)/usr/sbin/entware-install.sh -e "/STUBBYNO-BEGIN/,/STUBBYNO-END/d"
endif
endif # TCONFIG_USB
endif # TOMATO64

# ovpn up/down/etc scripts
ifeq ($(TCONFIG_OPENVPN),y)
	install -m 0700 updown-client.sh $(INSTALLDIR)/usr/sbin
	install -m 0700 vpnrouting.sh $(INSTALLDIR)/usr/sbin
endif

# cron helper
	install -m 0700 cru $(INSTALLDIR)/usr/sbin

# system info
	install -m 0700 sysinfo $(INSTALLDIR)/usr/sbin

# nvram aliases used in other scripts
	install -m 0700 nvram_ops $(INSTALLDIR)/usr/sbin

# network discovery script for status-devices page
ifeq ($(or $(TCONFIG_BCMARM),$(TCONFIG_MIPSR2)),y)
	install -m 0755 discovery.sh $(INSTALLDIR)/usr/sbin
endif

# certificate generator
ifneq ($(TCONFIG_HTTPS),)
	install -m 0500 gencert.sh $(INSTALLDIR)/usr/sbin
endif

# firewall simple_lock/simple_unlock helper && kill switch helper
ifeq ($(or $(TCONFIG_OPENVPN),$(TCONFIG_WIREGUARD)),y)
	install -m 0755 simple_lock_unlock.sh $(INSTALLDIR)/usr/sbin
	install -m 0755 ks_helper.sh $(INSTALLDIR)/usr/sbin
endif

# distinguish version if ARM or MIPS
ifeq ($(TCONFIG_OPENVPN),y)
ifneq ($(TCONFIG_BCMARM),y)
	sed -i $(INSTALLDIR)/usr/sbin/vpnrouting.sh -e "/BCMARM-BEGIN/,/BCMARM-END/d"
else
	sed -i $(INSTALLDIR)/usr/sbin/vpnrouting.sh -e "/BCMARMNO-BEGIN/,/BCMARMNO-END/d"
endif
ifeq ($(TCONFIG_TOMATO64),y)
	sed -i $(INSTALLDIR)/usr/sbin/vpnrouting.sh -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
else
	sed -i $(INSTALLDIR)/usr/sbin/vpnrouting.sh -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
endif #TOMATO64
endif

ifeq ($(TCONFIG_TOMATO64),y)
	sed -i $(INSTALLDIR)/usr/sbin/adblock -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/usr/sbin/mymotd -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/usr/sbin/tomatoanon -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"
	sed -i $(INSTALLDIR)/usr/sbin/webmon_bkp -e "/TOMATO64-REMOVE-BEGIN/,/TOMATO64-REMOVE-END/d"

ifeq ($(PLATFORM_X86_64),y)
	install -m 0700 entware-install-x86_64.sh $(INSTALLDIR)/usr/sbin/entware-install.sh
else
	sed -i $(INSTALLDIR)/usr/sbin/tomatoanon -e "/TOMATO64-X86_64-BEGIN/,/TOMATO64-X86_64-END/d"
endif #PLATFORM_X86_64

# TomatoAnon wireless driver version: bcm53xx reports the proprietary wl driver (or
# mac80211 when b43-next runs the radios), every other target reports the mac80211
# stack version (exported by mac80211.mk).
ifeq ($(PLATFORM_BCM53XX),y)
	sed -i $(INSTALLDIR)/usr/sbin/tomatoanon -e "/TOMATO64-MAC80211-BEGIN/,/TOMATO64-MAC80211-END/d"
else
	sed -i $(INSTALLDIR)/usr/sbin/tomatoanon -e "/TOMATO64-BCM53XX-BEGIN/,/TOMATO64-BCM53XX-END/d"
endif #PLATFORM_BCM53XX
	sed -i $(INSTALLDIR)/usr/sbin/tomatoanon -e "s/@MAC80211_VERSION@/$(MAC80211_VERSION)/"

ifeq ($(PLATFORM_ARM64),y)
	install -m 0700 entware-install-AARCH64.sh $(INSTALLDIR)/usr/sbin/entware-install.sh
endif #PLATFORM_ARM64

ifeq ($(PLATFORM_ARM),y)
	install -m 0700 entware-install-ARM.sh $(INSTALLDIR)/usr/sbin/entware-install.sh
endif #PLATFORM_ARM

else #TOMATO64
	sed -i $(INSTALLDIR)/usr/sbin/adblock -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/usr/sbin/mymotd -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/usr/sbin/tomatoanon -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
	sed -i $(INSTALLDIR)/usr/sbin/webmon_bkp -e "/TOMATO64-BEGIN/,/TOMATO64-END/d"
endif #TOMATO64

# clean up
	cd $(INSTALLDIR)/usr/sbin && \
		for F in tomatoanon adblock ttb optware-install.sh entware-install.sh vpnrouting.sh mymotd switch4g mwwatchdog dnscrypt-update.sh webmon_bkp; do \
			[ -f $(INSTALLDIR)/usr/sbin/$$F ] && sed -i $$F \
			-e "/STUBBY-BEGIN/d"	-e "/STUBBY-END/d" \
			-e "/STUBBYNO-BEGIN/d"	-e "/STUBBYNO-END/d" \
			-e "/BCMARM-BEGIN/d"	-e "/BCMARM-END/d" \
			-e "/BCMARMNO-BEGIN/d"	-e "/BCMARMNO-END/d" \
			-e "/BBT-BEGIN/d"	-e "/BBT-END/d" \
			-e "/IPV6-BEGIN/d"	-e "/IPV6-END/d" \
			-e "/IPV6NO-BEGIN/d"	-e "/IPV6NO-END/d" \
			-e "/TOMATO64-BEGIN/d"	-e "/TOMATO64-END/d" \
			-e "/TOMATO64-REMOVE-BEGIN/d"	-e "/TOMATO64-REMOVE-END/d" \
			-e "/TOMATO64-X86_64-BEGIN/d"	-e "/TOMATO64-X86_64-END/d" \
			-e "/TOMATO64-BCM53XX-BEGIN/d"	-e "/TOMATO64-BCM53XX-END/d" \
			-e "/TOMATO64-MAC80211-BEGIN/d"	-e "/TOMATO64-MAC80211-END/d" \
			|| true; \
		done

ifneq ($(TCONFIG_TOMATO64),y)
	cd $(INSTALLDIR)/usr/sbin && \
		for F in switch3g switch4g wwansignal mwwatchdog dnscrypt-update.sh ntp2ip tomatoanon adblock ttb mymotd sysinfo-helper linkagg webmon_bkp optware-install.sh entware-install.sh updown-client.sh vpnrouting.sh cru sysinfo stealthMode gencert.sh; do \
			[ -f $(INSTALLDIR)/usr/sbin/$$F ] && { \
				sed -i $$F -e "/^#!/p" -e "/^\s*#/d"; \
				sed -i $$F -e '/^\/\*\s*$$/,/\*\//! { s/^\s\+//; s/\s\+$$//; /^$$/d }'; \
			} || true; \
	done
ifeq ($(or $(TCONFIG_BT),$(TCONFIG_NGINX)),y)
	cd $(INSTALLDIR)/usr/bin && \
		for F in mycheck btcheck; do \
			[ -f $(INSTALLDIR)/usr/bin/$$F ] && { \
				sed -i $$F -e "/^#!/p" -e "/^\s*#/d"; \
				sed -i $$F -e '/^\/\*\s*$$/,/\*\//! { s/^\s\+//; s/\s\+$$//; /^$$/d }'; \
			} || true; \
	done
endif
endif #TOMATO64

clean:
