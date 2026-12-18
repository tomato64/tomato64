ALL_CPPFLAGS = -fPIC
ALL_CPPFLAGS += -std=gnu17
ALL_CPPFLAGS += -DTOMATO64
ALL_CPPFLAGS += -DBCMARM
ALL_CPPFLAGS += -I.
ALL_CPPFLAGS += -Iinclude
ALL_CPPFLAGS += -Icommon/include
ALL_CPPFLAGS += -Ibcmwifi/include
ALL_CPPFLAGS += $(CPPFLAGS)

ifeq ($(PLATFORM_X86_64),y)
ALL_CPPFLAGS += -DTOMATO64_X86_64
endif

ifeq ($(PLATFORM_ARM64),y)
ALL_CPPFLAGS += -DTOMATO64_ARM64
endif

ifeq ($(PLATFORM_HAS_FAN),y)
ALL_CPPFLAGS += -DTOMATO64_HAS_FAN
endif

ifeq ($(PLATFORM_HAS_MT7996APP),y)
ALL_CPPFLAGS += -DTOMATO64_HAS_MT7996APP
endif

ifeq ($(PLATFORM_HAS_BONDING),y)
ALL_CPPFLAGS += -DTOMATO64_HAS_BONDING
endif

ifeq ($(PLATFORM_MT6000),y)
ALL_CPPFLAGS += -DTOMATO64_MT6000
endif

ifeq ($(PLATFORM_MT3600BE),y)
ALL_CPPFLAGS += -DTOMATO64_MT3600BE
endif

ifeq ($(PLATFORM_BE12PRO),y)
ALL_CPPFLAGS += -DTOMATO64_BE12PRO
endif

ifeq ($(PLATFORM_BE14000),y)
ALL_CPPFLAGS += -DTOMATO64_BE14000
endif

ifeq ($(PLATFORM_BPIR3),y)
ALL_CPPFLAGS += -DTOMATO64_BPIR3
endif

ifeq ($(PLATFORM_BPIR3MINI),y)
ALL_CPPFLAGS += -DTOMATO64_BPIR3MINI
endif

ifeq ($(PLATFORM_RPI4),y)
ALL_CPPFLAGS += -DTOMATO64_RPI4
endif

ifeq ($(PLATFORM_R6S),y)
ALL_CPPFLAGS += -DTOMATO64_R6S
endif

ifeq ($(PLATFORM_R5S),y)
ALL_CPPFLAGS += -DTOMATO64_R5S
endif

ifeq ($(PLATFORM_R76S),y)
ALL_CPPFLAGS += -DTOMATO64_R76S
endif

ifeq ($(PLATFORM_ARM),y)
ALL_CPPFLAGS += -DTOMATO64_ARM
endif

ifeq ($(PLATFORM_BCM53XX),y)
ALL_CPPFLAGS += -DTOMATO64_BCM53XX
endif

ifeq ($(PLATFORM_ARMSR),y)
ALL_CPPFLAGS += -DTOMATO64_ARMSR
endif

ifeq ($(PLATFORM_WIFI),y)
ALL_CPPFLAGS += -DTOMATO64_WIFI
endif

ALL_CFLAGS = -fPIC
ALL_CFLAGS += $(CFLAGS)

ALL_LDFLAGS = -fPIC
ALL_LDFLAGS += $(LDFLAGS)

ifeq ($(TOMATO_EXPERIMENTAL),1)
ALL_CFLAGS += -DDEBUG_LOGMSG
endif

OBJS = shutils.o wl.o wl_linux.o linux_timer.o defaults.o id.o misc.o \
       led.o led_sysfs.o version.o base64.o files.o strings.o process.o nvparse.o \
       bb_uuid.o usb.o ndpi.o

ifeq ($(PLATFORM_BCM53XX),y)
OBJS += wlif_utils.o
endif

OBJS += \
$(BUSYBOX_DIR)/util-linux/volume_id/ext.o \
$(BUSYBOX_DIR)/util-linux/volume_id/util2.o \
$(BUSYBOX_DIR)/util-linux/volume_id/fat.o \
$(BUSYBOX_DIR)/util-linux/volume_id/ntfs.o \
$(BUSYBOX_DIR)/util-linux/volume_id/exfat.o \
$(BUSYBOX_DIR)/util-linux/volume_id/btrfs.o \
$(BUSYBOX_DIR)/util-linux/volume_id/linux_swap.o

# usb.c is USB storage support only (its declarations in shared.h are
# TCONFIG_USB-only), and busybox's volume_id probes plus the bb_uuid.c shim
# exist only for its label/UUID lookup - they need usb.c's xmalloc,
# xrealloc and full_read. Boards without a USB port leave all of it out.
ifneq ($(TCONFIG_USB),y)
OBJS := $(filter-out usb.o bb_uuid.o $(BUSYBOX_DIR)/util-linux/volume_id/%,$(OBJS))
endif

all: libshared.so libshared.a

libshared.so: $(OBJS)
	@echo " [shared] LD $@"
	@$(CC) $(ALL_CPPFLAGS) $(ALL_CFLAGS) $(ALL_LDFLAGS) -shared -o $@ $^

libshared.a: $(OBJS)
	@echo " [shared] AR $@"
	@rm -f $@
	@$(AR) cruv $@ $^

install: all
	@echo " [shared] Installing as $(INSTALLDIR)/usr/lib/libshared.so"
	@install -d $(INSTALLDIR)/usr/lib
	@install -m 755 libshared.so $(INSTALLDIR)/usr/lib
	@$(STRIP) $(INSTALLDIR)/usr/lib/libshared.so

clean:
	rm -f *.o *.so *.a .*.depend

%.o: %.c
	@echo " [shared] CC $@"
	@$(CC) $(ALL_CPPFLAGS) $(ALL_CFLAGS) -o $@ -c $<

ifeq ($(PLATFORM_BCM53XX),y)
defaults.o: defaults.c
	@echo " [shared] CC $@ (+SDK6 wl defaults)"
	@$(CC) $(ALL_CPPFLAGS) -DCONFIG_BCMWL5 -DCONFIG_BCMWL6 $(ALL_CFLAGS) -o $@ -c $<
endif

genversion:
	./gen_tomato_version.h.sh

genconfig:
	./gen_tomato_config.h.sh

.PHONY: genconfig
