################################################################################
#
# b43-next
#
################################################################################

# The revision OpenWrt packages (openwrt/openwrt#26717)
B43_NEXT_VERSION = 78c3cfd772bb98bcb0a1053033d48cdf7ea93115
B43_NEXT_SITE = $(call github,aleferri,b43-next,$(B43_NEXT_VERSION))
B43_NEXT_LICENSE = GPL-2.0, PROPRIETARY (firmware)
B43_NEXT_LICENSE_FILES = LICENSE
B43_NEXT_DEPENDENCIES = mac80211 host-b43-fwcutter

# Firmware 784.2, the only one with AC-PHY files, is cut out of this driver.
B43_NEXT_FW_VERSION = 6.30.163.46
B43_NEXT_FW_SOURCE = broadcom-wl-$(B43_NEXT_FW_VERSION).tar.bz2
B43_NEXT_EXTRA_DOWNLOADS = https://downloads.sourceforge.net/project/b43-firmware/$(B43_NEXT_FW_SOURCE)

# What the driver asks for, per radio (b43_try_request_fw() in b43-next/fw.c):
# BCM4360/BCM4352 (AC, core rev 42), BCM4331 (HT, 29), BCM43217 (N, 30).
B43_NEXT_FW_FILES = \
	ucode42 ac1initvals42 ac1bsinitvals42 \
	ucode29_mimo ht0initvals29 ht0bsinitvals29 \
	ucode30_mimo n16initvals30 n16bsinitvals30

# The driver brings its own bcma and PCI bridge, bound through the module's PCI
# IDs. The kernel's bridge claims the same devices and is built in, so with it
# enabled every radio would have to be unbound and handed over at boot; that is
# all upstream's udev rule does, and why it is not installed. (OpenWrt builds
# with B43_NEXT_KERNEL_BUS=y instead, on bcma patches we do not carry.)
define B43_NEXT_LINUX_CONFIG_FIXUPS
	$(call KCONFIG_DISABLE_OPT,CONFIG_BCMA_HOST_PCI)
	$(call KCONFIG_ENABLE_OPT,CONFIG_CORDIC)
endef

# mac80211 comes from the backports, not from the kernel's .config: flags as in
# OpenWrt's package. B43_NEXT_DFS allows AP mode on radar channels (AC-PHY only;
# upstream: not a certified detector). It needs CFG80211_CERTIFICATION_ONUS,
# which package/mac80211/config_base sets.
B43_NEXT_MODULE_MAKE_OPTS = \
	CONFIG_MAC80211=m \
	CONFIG_MAC80211_LEDS=y \
	B43_NEXT_PHYS=ac,ht,n \
	CONFIG_CFG80211_CERTIFICATION_ONUS=y \
	B43_NEXT_DFS=y \
	B43_NEXT_CSA=y \
	KBUILD_EXTRA_SYMBOLS="$(call tomato64-extra-symvers,b43-next)" \
	NOSTDINC_FLAGS="-nostdinc \
		-I$(STAGING_DIR)/usr/include/mac80211-backport/uapi \
		-I$(STAGING_DIR)/usr/include/mac80211-backport \
		-I$(STAGING_DIR)/usr/include/mac80211/uapi \
		-I$(STAGING_DIR)/usr/include/mac80211 \
		-include backport/autoconf.h \
		-include backport/backport.h"

define B43_NEXT_EXTRACT_FW
	mkdir -p $(@D)/fw
	$(call suitable-extractor,$(B43_NEXT_FW_SOURCE)) \
		$(B43_NEXT_DL_DIR)/$(B43_NEXT_FW_SOURCE) | \
		$(TAR) -C $(@D)/fw $(TAR_OPTIONS) -
endef
B43_NEXT_POST_EXTRACT_HOOKS += B43_NEXT_EXTRACT_FW

define B43_NEXT_BUILD_CMDS
	$(HOST_DIR)/bin/b43-fwcutter -w $(@D)/fw \
		$(@D)/fw/broadcom-wl-$(B43_NEXT_FW_VERSION).wl_apsta.o
endef

define B43_NEXT_INSTALL_TARGET_CMDS
	$(foreach f,$(B43_NEXT_FW_FILES), \
		$(INSTALL) -D -m 0644 $(@D)/fw/b43/$(f).fw \
			$(TARGET_DIR)/lib/firmware/b43/$(f).fw$(sep))
endef

$(eval $(kernel-module))
$(eval $(generic-package))
