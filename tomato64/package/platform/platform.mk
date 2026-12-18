################################################################################
#
# platform
#
################################################################################

ifeq ($(BR2_PACKAGE_PLATFORM_X86_64),y)
export PLATFORM_X86_64=y
export PLATFORM_WIFI=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_ARM64),y)
export PLATFORM_ARM64=y
export PLATFORM_WIFI=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_HAS_POWEROFF),y)
export PLATFORM_HAS_POWEROFF=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_HAS_WLTEMP),y)
export PLATFORM_HAS_WLTEMP=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_HAS_FAN),y)
export PLATFORM_HAS_FAN=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_HAS_BRIDGER),y)
export PLATFORM_HAS_BRIDGER=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_HAS_WED),y)
export PLATFORM_HAS_WED=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_HAS_BONDING),y)
export PLATFORM_HAS_BONDING=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_HAS_MT7996APP),y)
export PLATFORM_HAS_MT7996APP=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_HAS_UBI_SYSUPGRADE),y)
export PLATFORM_HAS_UBI_SYSUPGRADE=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_MT6000),y)
export PLATFORM_MT6000=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_MT3600BE),y)
export PLATFORM_MT3600BE=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_BE12PRO),y)
export PLATFORM_BE12PRO=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_BE14000),y)
export PLATFORM_BE14000=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_BPIR3),y)
export PLATFORM_BPIR3=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_BPIR3MINI),y)
export PLATFORM_BPIR3MINI=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_RPI4),y)
export PLATFORM_RPI4=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_R6S),y)
export PLATFORM_R6S=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_R76S),y)
export PLATFORM_R76S=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_R5S),y)
export PLATFORM_R5S=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_ARM),y)
export PLATFORM_ARM=y
export PLATFORM_WIFI=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_BCM53XX),y)
export PLATFORM_BCM53XX=y
endif

ifeq ($(BR2_PACKAGE_PLATFORM_ARMSR),y)
export PLATFORM_ARMSR=y
endif

$(eval $(generic-package))
