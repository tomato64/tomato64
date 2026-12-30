ALL_CPPFLAGS = -fPIC
ALL_CPPFLAGS += -std=gnu17
ALL_CPPFLAGS += -DTOMATO64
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

ifeq ($(PLATFORM_HAS_POWEROFF),y)
ALL_CPPFLAGS += -DTOMATO64_HAS_POWEROFF
endif

ifeq ($(PLATFORM_HAS_FAN),y)
ALL_CPPFLAGS += -DTOMATO64_HAS_FAN
endif

ifeq ($(PLATFORM_HAS_BRIDGER),y)
ALL_CPPFLAGS += -DTOMATO64_HAS_BRIDGER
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

ALL_CFLAGS = -fPIC
ALL_CFLAGS += $(CFLAGS)

ALL_LDFLAGS = -fPIC
ALL_LDFLAGS += -lshared -lnvram
ALL_LDFLAGS += $(LDFLAGS)

ifeq ($(TOMATO_EXPERIMENTAL),1)
ALL_CFLAGS += -DDEBUG_LOGMSG
endif

OBJS := rc.o init.o interface.o network.o wan.o services.o dhcp.o \
	firewall.o ppp.o telssh.o listen.o redial.o wanlink.o \
	led.o qos.o forward.o misc.o restrict.o \
	gpio.o sched.o bwlimit.o arpbind.o tomatoanon.o mwan.o pbr.o \
	dnsmasq.o format.o

OBJS += wifi.o
OBJS += quotas.o
OBJS += bridger.o
OBJS += bonding.o
OBJS += wan_bridge.o
OBJS += mt7996app.o

# mtd.o buttons.o wnas.o bcmutils.o

ifeq ($(PLATFORM_BCM53XX),y)
OBJS += wnas.o
OBJS += bcm53xx_board.o
endif

ifeq ($(TCONFIG_CTRLD),y)
 OBJS += ctrld.o
endif

ifeq ($(TCONFIG_RTNPLUS),y)
OBJS += blink.o blink_br.o
endif

ifeq ($(TCONFIG_ROAM),y)
OBJS += roamast.o
endif

ifeq ($(TCONFIG_BCMWL6),y)
OBJS += arpreq.o
endif

ifeq ($(TCONFIG_FANCTRL),y)
OBJS += phy_tempsense.o
endif

ifeq ($(TCONFIG_USB),y)
OBJS += usb.o
endif

ifeq ($(TCONFIG_DDNS),y)
OBJS += ddns.o
endif

ifeq ($(TCONFIG_CIFS),y)
OBJS += cifs.o
endif

ifeq ($(TCONFIG_DOCKER),y)
OBJS += docker.o docker_fw.o
endif

ifeq ($(TCONFIG_JFFS2),y)
OBJS += jffs2.o
endif

ifeq ($(TCONFIG_SAMBASRV),y)
OBJS += samba.o
endif

ifeq ($(TCONFIG_FTP),y)
OBJS += ftpd.o
endif

ifeq ($(TCONFIG_OPENVPN),y)
OBJS += openvpn.o
endif

ifeq ($(TCONFIG_WIREGUARD),y)
OBJS += wireguard.o curve25519.o
endif

ifeq ($(TCONFIG_TINC),y)
OBJS += tinc.o
endif

ifeq ($(TCONFIG_PPTPD),y)
OBJS += pptpd.o pptp_client.o
endif

ifeq ($(TCONFIG_NOCAT),y)
OBJS += nocat.o
endif

ifeq ($(TCONFIG_NGINX),y)
OBJS += nginx.o mysql.o
endif

ifeq ($(TCONFIG_BT),y)
OBJS += transmission.o
endif

ifeq ($(TCONFIG_NFS),y)
OBJS += nfs.o
endif

ifeq ($(TCONFIG_SNMP),y)
OBJS += snmp.o
endif

ifeq ($(TCONFIG_SDHC),y)
OBJS += mmc.o
endif

ifeq ($(TCONFIG_UPS),y)
OBJS += ups.o
endif

ifeq ($(TCONFIG_TOR),y)
OBJS += tor.o
endif

all: rc

rc: $(OBJS)
	@echo " [rc] CC $@"
	@$(CC) -zmuldefs $(ALL_CPPFLAGS) $(ALL_CFLAGS) $(ALL_LDFLAGS) -o $@ $^

install: all
	@echo "[rc] Installing..."
	@install -D rc $(INSTALLDIR)/sbin/rc
	@$(STRIP) $(INSTALLDIR)/sbin/rc
	@chmod 0500 $(INSTALLDIR)/sbin/rc

ifeq ($(TCONFIG_BCMARM),y)
	@cd $(INSTALLDIR)/sbin && ln -sf rc preinit
else
	@cd $(INSTALLDIR)/sbin && ln -sf rc init
endif
	@cd $(INSTALLDIR)/sbin && ln -sf rc console
	@cd $(INSTALLDIR)/sbin && ln -sf rc hotplug
	@cd $(INSTALLDIR)/sbin && ln -sf rc service
	@cd $(INSTALLDIR)/sbin && ln -sf rc buttons
ifeq ($(TCONFIG_RTNPLUS),y)
	@cd $(INSTALLDIR)/sbin && ln -sf rc blink
	@cd $(INSTALLDIR)/sbin && ln -sf rc blink_br
endif
ifeq ($(TCONFIG_FANCTRL),y)
	@cd $(INSTALLDIR)/sbin && ln -sf rc phy_tempsense
endif
	@cd $(INSTALLDIR)/sbin && ln -sf rc rcheck
	@cd $(INSTALLDIR)/sbin && ln -sf rc radio
	@cd $(INSTALLDIR)/sbin && ln -sf rc led
	@cd $(INSTALLDIR)/sbin && ln -sf rc reboot
	@cd $(INSTALLDIR)/sbin && ln -sf rc halt
	@cd $(INSTALLDIR)/sbin && ln -sf rc redial
	@cd $(INSTALLDIR)/sbin && ln -sf rc wanlink

	@cd $(INSTALLDIR)/sbin && ln -sf rc mwanroute

	@cd $(INSTALLDIR)/sbin && ln -sf rc gpio
	@cd $(INSTALLDIR)/sbin && ln -sf rc sched

	@cd $(INSTALLDIR)/sbin && ln -sf rc disconnected_pppoe
	@cd $(INSTALLDIR)/sbin && ln -sf rc listen
	@cd $(INSTALLDIR)/sbin && ln -sf rc ppp_event

	@cd $(INSTALLDIR)/sbin && ln -sf rc ntpd_synced

ifeq ($(TCONFIG_QUOTAS),y)
	@cd $(INSTALLDIR)/sbin && ln -sf rc quota_tick
endif

ifeq ($(TCONFIG_BCMARM),y)
	@cd $(INSTALLDIR)/sbin && ln -sf rc mtd-write2
	@cd $(INSTALLDIR)/sbin && ln -sf rc mtd-erase2
	@cd $(INSTALLDIR)/sbin && ln -sf rc nvram_erase
else
	@cd $(INSTALLDIR)/sbin && ln -sf rc mtd-write
	@cd $(INSTALLDIR)/sbin && ln -sf rc mtd-erase
endif
	@cd $(INSTALLDIR)/sbin && ln -sf rc mtd-unlock

	@cd $(INSTALLDIR)/sbin && ln -sf rc dhcpc-event
	@cd $(INSTALLDIR)/sbin && ln -sf rc dhcpc-release
	@cd $(INSTALLDIR)/sbin && ln -sf rc dhcpc-renew
	@cd $(INSTALLDIR)/sbin && ln -sf rc dhcpc-event-lan

	@cd $(INSTALLDIR)/sbin && ln -sf rc wldist

ifeq ($(TCONFIG_IPV6),y)
	@cd $(INSTALLDIR)/sbin && ln -sf rc dhcp6c-state
endif

ifeq ($(TCONFIG_DDNS),y)
	@cd $(INSTALLDIR)/sbin && ln -sf rc ddns-update
endif

ifeq ($(TCONFIG_CIFS),y)
	@cd $(INSTALLDIR)/sbin && ln -sf rc mount-cifs
endif

ifeq ($(TCONFIG_ROAM),y)
	@cd $(INSTALLDIR)/sbin && ln -sf rc roamast
endif
	@cd $(INSTALLDIR)/sbin && ln -sf rc ntpd_restart

clean:
	rm -f rc *.o .*.depend

size: rc
	mipsel-uclibc-nm --print-size --size-sort rc

%.o: %.c
	@echo " [rc] CC $@"
	@$(CC) $(ALL_CPPFLAGS) $(ALL_CFLAGS) -o $@ -c $<

ifeq ($(PLATFORM_BCM53XX),y)
init.o: init.c
	@echo " [rc] CC $@ (+CONFIG_BCMWL6A)"
	@$(CC) $(ALL_CPPFLAGS) -DCONFIG_BCMWL6A $(ALL_CFLAGS) -o $@ -c $<
endif

pswatch: pswatch.c
	$(CC) -o $@ $^
	$(STRIP) $@
	$(CPTMP)
