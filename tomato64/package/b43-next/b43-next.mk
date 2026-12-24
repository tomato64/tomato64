################################################################################
#
# b43-next
#
################################################################################

B43_NEXT_VERSION = 44b7ba4c606ccf3bbc9db0d850abf0ea8315dd19
B43_NEXT_SITE = $(call github,aleferri,b43-next,$(B43_NEXT_VERSION))
B43_NEXT_LICENSE = GPL-2.0

B43_NEXT_FW_SOURCE = broadcom-wl-6.30.163.46.tar.bz2
B43_NEXT_EXTRA_DOWNLOADS = https://downloads.sourceforge.net/project/b43-firmware/$(B43_NEXT_FW_SOURCE)

B43_NEXT_DEPENDENCIES = linux mac80211 host-b43-fwcutter

define B43_NEXT_EXTRACT_FW
	mkdir -p $(@D)/fw-extract
	tar -xjf $(B43_NEXT_DL_DIR)/$(B43_NEXT_FW_SOURCE) -C $(@D)/fw-extract
endef
B43_NEXT_POST_EXTRACT_HOOKS += B43_NEXT_EXTRACT_FW

define B43_NEXT_BUILD_CMDS
	$(TARGET_MAKE_ENV) \
	$(MAKE) \
	-C $(LINUX_DIR) \
	KCFLAGS="-fno-caller-saves " \
	HOSTCFLAGS="-O2 -I$(HOST_DIR)/include/ -Wall -Wmissing-prototypes -Wstrict-prototypes" \
	CROSS_COMPILE="$(TARGET_CROSS)" \
	ARCH="$(KERNEL_ARCH)" \
	KBUILD_HAVE_NLS=no \
	KBUILD_BUILD_USER="" \
	KBUILD_BUILD_HOST="" \
	KBUILD_BUILD_TIMESTAMP="$(shell perl -e 'print scalar gmtime($(SOURCE_DATE_EPOCH))')" \
	KBUILD_BUILD_VERSION="0" \
	KBUILD_HOSTLDFLAGS="-L$(HOST_DIR)/lib" \
	CONFIG_SHELL="bash" \
	V='' \
	cmd_syscalls= \
	KBUILD_EXTRA_SYMBOLS="$(BR2_EXTERNAL_TOMATO64_PATH)/package/mac80211/gpio-button-hotplug.symvers $(call tomato64-extra-symvers,b43-next)" \
	CC=$(TARGET_CC) \
	KERNELRELEASE=$(LINUX_VERSION) \
	CONFIG_MAC80211=m \
	B43_NEXT_PHYS=ac \
	B43_NEXT_CSA=y \
	M="$(@D)" \
	NOSTDINC_FLAGS="-nostdinc -isystem $(TARGET_DIR)/include -I$(@D) -I$(STAGING_DIR)/usr/include/mac80211-backport/uapi -I$(STAGING_DIR)/usr/include/mac80211-backport -I$(STAGING_DIR)/usr/include/mac80211/uapi -I$(STAGING_DIR)/usr/include/mac80211 -include backport/autoconf.h -include backport/backport.h -DCONFIG_MAC80211_MESH" \
	modules
endef

define B43_NEXT_INSTALL_TARGET_CMDS
	mkdir -p $(TARGET_DIR)/lib/modules/$(LINUX_VERSION)/wifi
	$(INSTALL) -m 0644 $(@D)/b43-next.ko $(TARGET_DIR)/lib/modules/$(LINUX_VERSION)/wifi/
	$(TARGET_CROSS)strip --strip-debug $(TARGET_DIR)/lib/modules/$(LINUX_VERSION)/wifi/b43-next.ko

	$(INSTALL) -D -m 0644 $(@D)/modprobe.d/b43-next.conf $(TARGET_DIR)/etc/modprobe.d/b43-next.conf
	$(INSTALL) -D -m 0644 $(@D)/udev/70-b43-next.rules $(TARGET_DIR)/lib/udev/rules.d/70-b43-next.rules
	$(INSTALL) -D -m 0755 $(@D)/udev/b43-next-bind $(TARGET_DIR)/lib/udev/b43-next-bind
	sed -i 's/modinfo b43_next/modinfo b43-next/g' $(TARGET_DIR)/lib/udev/b43-next-bind
	python3 -c 'p="$(TARGET_DIR)/lib/udev/b43-next-bind"; s=open(p).read(); s=s.replace("claims() {\n", "claims() {\n\tmodalias=$$(cat \"$$dev/modalias\") || return 1\n\tcase \"$$modalias\" in pci:v000014E4d000043A[012]*|pci:v000014E4d00004331*|pci:v000014E4d0000435[23789]*|pci:v000014E4d000043B[12A]*|pci:v000014E4d0000432[89BC]*) return 0 ;; esac\n", 1); open(p,"w").write(s)'

	mkdir -p $(@D)/fw-cut $(TARGET_DIR)/lib/firmware/b43
	$(HOST_DIR)/bin/b43-fwcutter -w $(@D)/fw-cut $(@D)/fw-extract/broadcom-wl-6.30.163.46.wl_apsta.o
	$(INSTALL) -m 0644 $(@D)/fw-cut/b43/ucode42.fw $(TARGET_DIR)/lib/firmware/b43/
	$(INSTALL) -m 0644 $(@D)/fw-cut/b43/ac1initvals42.fw $(TARGET_DIR)/lib/firmware/b43/
	$(INSTALL) -m 0644 $(@D)/fw-cut/b43/ac1bsinitvals42.fw $(TARGET_DIR)/lib/firmware/b43/
endef

define B43_NEXT_LINUX_CONFIG_FIXUPS
	$(call KCONFIG_ENABLE_OPT,CONFIG_BCMA_HOST_PCI)
endef

$(eval $(generic-package))
