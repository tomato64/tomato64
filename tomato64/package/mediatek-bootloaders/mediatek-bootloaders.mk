################################################################################
#
# mediatek-bootloaders
#
################################################################################

# Builds the Banana Pi BPI-R3 eMMC boot chain (TF-A BL2 + U-Boot FIP) from
# source. Buildroot's uboot and arm-trusted-firmware packages build one
# configuration each, and on the BPI-R3 that is the SD card chain
# (BOOT_DEVICE=sdmmc, mt7986a_bpi-r3-sd). This package builds the second,
# eMMC chain itself, from the same pinned sources and the same patches, so the
# two can never drift apart:
#
# - U-Boot: the same tarball as the uboot package (shared download directory;
#   it is already exempt from hash checking for a custom U-Boot version, see
#   boot/uboot/uboot.mk), patched with BR2_TARGET_UBOOT_PATCH and built with
#   the uboot package's make options for the eMMC defconfig. It needs its own
#   extracted copy: U-Boot refuses an O= build from a source tree that has an
#   in-tree build, which the uboot package leaves behind.
#
# - TF-A: a copy of the arm-trusted-firmware package's already patched source,
#   built with that package's make options and targets, with only BOOT_DEVICE
#   changed to emmc.
#
# - FIP: fiptool from that TF-A copy packs BL31 and u-boot.bin, the same way
#   board/arm64/bpir3/post-build.sh does it for the SD card.
#
# The output names are OpenWrt's, and they are what
# board/arm64/bpir3/genimage-emmc.cfg expects.

MEDIATEK_BOOTLOADERS_VERSION = $(UBOOT_VERSION)
MEDIATEK_BOOTLOADERS_SITE = $(UBOOT_SITE)
MEDIATEK_BOOTLOADERS_SOURCE = $(UBOOT_SOURCE)
MEDIATEK_BOOTLOADERS_DL_SUBDIR = uboot
MEDIATEK_BOOTLOADERS_LICENSE = GPL-2.0+ (U-Boot), BSD-3-Clause (TF-A)
MEDIATEK_BOOTLOADERS_LICENSE_FILES = Licenses/gpl-2.0.txt
MEDIATEK_BOOTLOADERS_INSTALL_TARGET = NO
MEDIATEK_BOOTLOADERS_INSTALL_IMAGES = YES
MEDIATEK_BOOTLOADERS_DEPENDENCIES = uboot arm-trusted-firmware host-openssl

MEDIATEK_BOOTLOADERS_UBOOT_DEFCONFIG = mt7986a_bpi-r3-emmc_defconfig
MEDIATEK_BOOTLOADERS_BOOT_DEVICE = emmc
MEDIATEK_BOOTLOADERS_BL2_IMAGE = mt7986-emmc-ddr4-bl2.img
MEDIATEK_BOOTLOADERS_FIP_IMAGE = mt7986_bananapi_bpi-r3-emmc-u-boot.fip

# Inside the U-Boot build directory; U-Boot's build does not descend into it.
MEDIATEK_BOOTLOADERS_ATF_DIR = $(@D)/tomato64-atf
MEDIATEK_BOOTLOADERS_ATF_IMG_DIR = \
	$(MEDIATEK_BOOTLOADERS_ATF_DIR)/build/$(ARM_TRUSTED_FIRMWARE_PLATFORM)/$(if $(ARM_TRUSTED_FIRMWARE_TARGET_BOARD),$(ARM_TRUSTED_FIRMWARE_TARGET_BOARD)/)$(if $(BR2_TARGET_ARM_TRUSTED_FIRMWARE_DEBUG),debug,release)

# The arm-trusted-firmware package's targets carry the board's make variables
# (BR2_TARGET_ARM_TRUSTED_FIRMWARE_ADDITIONAL_TARGETS); swap the boot device.
MEDIATEK_BOOTLOADERS_ATF_MAKE_TARGETS = \
	$(filter-out BOOT_DEVICE=%,$(ARM_TRUSTED_FIRMWARE_MAKE_TARGETS)) \
	BOOT_DEVICE=$(MEDIATEK_BOOTLOADERS_BOOT_DEVICE)

# Same patches as the uboot package (BR2_TARGET_UBOOT_PATCH: dirs or files).
define MEDIATEK_BOOTLOADERS_APPLY_UBOOT_PATCHES
	for p in $(filter-out ftp://% http://% https://%,$(UBOOT_PATCHES)) ; do \
		if test -d $$p ; then \
			$(APPLY_PATCHES) $(@D) $$p \*.patch || exit 1 ; \
		else \
			$(APPLY_PATCHES) $(@D) `dirname $$p` `basename $$p` || exit 1; \
		fi \
	done
endef
MEDIATEK_BOOTLOADERS_POST_PATCH_HOOKS += MEDIATEK_BOOTLOADERS_APPLY_UBOOT_PATCHES

MEDIATEK_BOOTLOADERS_UBOOT_MAKE = \
	$(TARGET_CONFIGURE_OPTS) \
		PKG_CONFIG="$(PKG_CONFIG_HOST_BINARY)" \
		PKG_CONFIG_SYSROOT_DIR="/" \
		PKG_CONFIG_ALLOW_SYSTEM_CFLAGS=1 \
		PKG_CONFIG_ALLOW_SYSTEM_LIBS=1 \
		PKG_CONFIG_LIBDIR="$(HOST_DIR)/lib/pkgconfig:$(HOST_DIR)/share/pkgconfig" \
		$(UBOOT_MAKE) -C $(@D) $(UBOOT_MAKE_OPTS) \
		BL31=$(MEDIATEK_BOOTLOADERS_ATF_IMG_DIR)/bl31.bin

define MEDIATEK_BOOTLOADERS_BUILD_CMDS
	# TF-A: copy the arm-trusted-firmware package's patched source (it is a
	# dependency, so it is complete by now), without its build output.
	rm -rf $(MEDIATEK_BOOTLOADERS_ATF_DIR)
	rsync -a \
		--exclude=/build \
		--exclude='/.stamp_*' \
		--exclude='/.files-list*' \
		--exclude='/.br_filelist' \
		$(ARM_TRUSTED_FIRMWARE_DIR)/ $(MEDIATEK_BOOTLOADERS_ATF_DIR)/
	$(ARM_TRUSTED_FIRMWARE_MAKE_ENV) $(MAKE) -C $(MEDIATEK_BOOTLOADERS_ATF_DIR) \
		$(ARM_TRUSTED_FIRMWARE_MAKE_OPTS) \
		$(MEDIATEK_BOOTLOADERS_ATF_MAKE_TARGETS)

	# U-Boot for eMMC.
	$(MEDIATEK_BOOTLOADERS_UBOOT_MAKE) $(MEDIATEK_BOOTLOADERS_UBOOT_DEFCONFIG)
	$(MEDIATEK_BOOTLOADERS_UBOOT_MAKE)

	# FIP: BL31 + U-Boot.
	$(TARGET_MAKE_ENV) $(MAKE) -C $(MEDIATEK_BOOTLOADERS_ATF_DIR)/tools/fiptool \
		HOSTCC="$(HOSTCC) $(HOST_LDFLAGS)" \
		OPENSSL_DIR=$(HOST_DIR)
	rm -f $(@D)/tomato64-emmc-u-boot.fip
	$(MEDIATEK_BOOTLOADERS_ATF_DIR)/tools/fiptool/fiptool create \
		--soc-fw $(MEDIATEK_BOOTLOADERS_ATF_IMG_DIR)/bl31.bin \
		--nt-fw $(@D)/u-boot.bin \
		$(@D)/tomato64-emmc-u-boot.fip
endef

define MEDIATEK_BOOTLOADERS_INSTALL_IMAGES_CMDS
	$(INSTALL) -D -m 0644 $(MEDIATEK_BOOTLOADERS_ATF_IMG_DIR)/bl2.img \
		$(BINARIES_DIR)/$(MEDIATEK_BOOTLOADERS_BL2_IMAGE)
	$(INSTALL) -D -m 0644 $(@D)/tomato64-emmc-u-boot.fip \
		$(BINARIES_DIR)/$(MEDIATEK_BOOTLOADERS_FIP_IMAGE)
endef

$(eval $(generic-package))
