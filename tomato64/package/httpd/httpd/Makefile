ALL_CPPFLAGS = -fPIC
ALL_CPPFLAGS += -std=gnu17
ALL_CPPFLAGS += -DTOMATO64
ALL_CPPFLAGS += -DTTYD_PROXY
ALL_CPPFLAGS += -DUSE_OPENSSL
ALL_CPPFLAGS += -I.
ALL_CPPFLAGS += -I$(BR2_EXTERNAL_TOMATO64_PATH)/package/libshared/shared
ALL_CPPFLAGS += -I$(BR2_EXTERNAL_TOMATO64_PATH)/package/libshared/shared/include
ALL_CPPFLAGS += -I$(BR2_EXTERNAL_TOMATO64_PATH)/package/libshared/shared/common/include
ALL_CPPFLAGS += -I$(BR2_EXTERNAL_TOMATO64_PATH)/package/libshared/shared/bcmwifi/include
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

ifeq ($(PLATFORM_HAS_UBI_SYSUPGRADE),y)
ALL_CPPFLAGS += -DTOMATO64_HAS_UBI_SYSUPGRADE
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
ALL_LDFLAGS += -Wl,--start-group -lmssl -lssl -lcrypto -lshared -lnvram -Wl,--end-group
ALL_LDFLAGS += $(LDFLAGS)

ifeq ($(TOMATO_EXPERIMENTAL),1)
ALL_CFLAGS += -DDEBUG_LOGMSG
endif

OBJS  = httpd.o cgi.o tomato.o version.o misc.o dhcp.o upgrade.o \
	traceping.o parser.o ctnf.o nvram.o log.o webio.o \
	wl.o devlist.o ddns.o config.o bwm.o utf8.o cpuinfo.o \
	iptraffic.o #blackhole.o

ifeq ($(TCONFIG_UPNP),y)
OBJS += upnp.o
endif

# TOMATO64 WiFi helper library
OBJS += wlhelper.o wlmlo.o

# TOMATO64 JSON API
OBJS += api.o

# TOMATO64 Admin > Storage health (eMMC / NAND / UBI / SMART)
OBJS += storage.o

# Front-panel screen, from the web UI (BE14000 only - the one board with one)
ifeq ($(PLATFORM_BE14000),y)
OBJS += panel.o
endif

# Tools > Wireless Monitor: proxy to the mt7996app dashboard
ifeq ($(PLATFORM_HAS_MT7996APP),y)
OBJS += mt7996app.o
endif

# Advanced > Bonding: live bond state
ifeq ($(PLATFORM_HAS_BONDING),y)
OBJS += bonding.o
endif

# Administration > Docker: page data and stack actions
ifeq ($(TCONFIG_DOCKER),y)
OBJS += docker_api.o
endif

#ifeq ($(TCONFIG_USB),y)
OBJS += usb.o
OBJS += wwan.o
#endif

# Boards without a USB port build without TCONFIG_USB; drop the USB/WWAN
# handlers there, as the gate above would (their tomato.c entries are
# already TCONFIG_USB-only)
ifneq ($(TCONFIG_USB),y)
OBJS := $(filter-out usb.o wwan.o,$(OBJS))
endif

#ifeq ($(TCONFIG_NOCAT),y)
OBJS += nocat.o
#endif

#ifeq ($(TCONFIG_OPENVPN),y)
OBJS += openvpn.o
#endif

#ifeq ($(TCONFIG_PPTPD),y)
OBJS += pptpd.o
#endif

#ifeq ($(TCONFIG_IPERF),y)
OBJS += iperf.o
#endif

# WebSocket proxy support (ttyd)
ifneq ($(findstring -DTTYD_PROXY,$(ALL_CPPFLAGS)),)
OBJS += ttyd.o
endif

ifeq ($(TCONFIG_QUOTAS),y)
ALL_CPPFLAGS += -DTCONFIG_QUOTAS
ALL_LDFLAGS += -liptbwctl
OBJS += quotas.o
endif

all: httpd

httpd: $(OBJS)
	@echo " [httpd] CC $@"
	@$(CC) $(ALL_CPPFLAGS) $(ALL_CFLAGS) -o $@ $(OBJS) $(ALL_LDFLAGS)
ifneq ($(TCONFIG_BCMARM),y)
	$(SIZECHECK)
	$(CPTMP)
endif

install:
	@echo " [httpd] Installing to $(INSTALLDIR)"
	@install -D httpd $(INSTALLDIR)/usr/sbin/httpd
	@$(STRIP) $(INSTALLDIR)/usr/sbin/httpd
	@chmod 0500 $(INSTALLDIR)/usr/sbin/httpd

clean:
	rm -f httpd *.o .*.depend

size: httpd
ifneq ($(TCONFIG_BCMARM),y)
	mipsel-uclibc-nm --print-size --size-sort httpd
endif
	@true

%.o: %.c
	@echo " [httpd] CC $@"
	@$(CC) $(ALL_CPPFLAGS) $(ALL_CFLAGS) -o $@ -c $<

ifeq ($(PLATFORM_BCM53XX),y)
wl.o tomato.o devlist.o: %.o: %.c
	@echo " [httpd] CC $@ (+SDK6 wl)"
	@$(CC) $(ALL_CPPFLAGS) -DCONFIG_BCMWL5 -DCONFIG_BCMWL6 $(ALL_CFLAGS) -o $@ -c $<
endif
