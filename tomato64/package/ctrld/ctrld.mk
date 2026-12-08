################################################################################
#
# ctrld
#
################################################################################

CTRLD_VERSION = 1.5.12
CTRLD_SITE = $(call github,Control-D-Inc,ctrld,v$(CTRLD_VERSION))
CTRLD_LICENSE = MIT
CTRLD_LICENSE_FILES = LICENSE
CTRLD_GOMOD = github.com/Control-D-Inc/ctrld

CTRLD_BUILD_TARGETS = cmd/ctrld

# Upstream releases are pure Go; the version lives in the cmd/cli package
# (goreleaser's -X main.version never reaches it, so default to "dev").
CTRLD_GO_ENV = CGO_ENABLED=0
CTRLD_LDFLAGS = -s -w -X $(CTRLD_GOMOD)/cmd/cli.version=$(CTRLD_VERSION)

# Buildroot passes GOARM=7 for any ARMv7 CPU, which makes Go emit VFP
# instructions. Soft-float ARMv7 targets (bcm53xx: Cortex-A9 without
# VFP) would die with SIGILL, so keep the ARMv7 ISA but use soft float.
ifeq ($(BR2_ARM_SOFT_FLOAT),y)
CTRLD_GO_ENV += GOARM=$(GO_GOARM),softfloat
endif

# rc (rc/ctrld.c) execs /usr/sbin/ctrld, as in FreshTomato; golang-package
# would install to /usr/bin.
define CTRLD_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/bin/ctrld $(TARGET_DIR)/usr/sbin/ctrld
endef

$(eval $(golang-package))
