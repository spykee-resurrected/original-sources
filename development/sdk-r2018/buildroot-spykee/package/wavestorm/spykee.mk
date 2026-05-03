#############################################################
#
# spykee 
#
#############################################################


WS_SPYKEE_SRC:=$(TOPDIR)/package/wavestorm/spykee
WS_SPYKEE_BUILD_DIR:=$(BUILD_DIR)/wavestorm/spykee

ifeq ($(strip $(BR2_WAVESTORM_DEBUG)),y)
	SPYKEE_EXTRA_FLAGS="DO_DEBUG=y"
endif

$(WS_SPYKEE_BUILD_DIR)/.unpacked:
	mkdir -p $(BUILD_DIR)/wavestorm
	cp -a $(WS_SPYKEE_SRC) $(WS_SPYKEE_BUILD_DIR)
	touch $(WS_SPYKEE_BUILD_DIR)/.unpacked

$(WS_SPYKEE_BUILD_DIR)/spykee: $(WS_SPYKEE_BUILD_DIR)/.unpacked
	CFLAGS="-Os -mtune=arm926ejs -march=armv5" $(MAKE) -C $(WS_SPYKEE_BUILD_DIR) CROSS_COMPILE=$(STAGING_DIR)/bin/arm-linux- EMBEDDED=y MTD_DEVICE="/dev/mtd2" $(SPYKEE_EXTRA_FLAGS)

$(TARGET_DIR)/usr/bin/set-leds: $(WS_SPYKEE_BUILD_DIR)/spykee
	install -D $(WS_SPYKEE_BUILD_DIR)/set-leds $(TARGET_DIR)/usr/bin/set-leds
	install -D $(WS_SPYKEE_BUILD_DIR)/ledsd $(TARGET_DIR)/usr/bin/ledsd
	install -D $(WS_SPYKEE_BUILD_DIR)/leds.conf $(TARGET_DIR)/etc/leds.conf
	install -D $(WS_SPYKEE_BUILD_DIR)/msg_leds $(TARGET_DIR)/usr/bin/msg_leds
	install -D $(WS_SPYKEE_BUILD_DIR)/libflash.so $(STAGING_DIR)/usr/lib/libflash.so
	install -D $(WS_SPYKEE_BUILD_DIR)/libflash.so $(TARGET_DIR)/usr/lib/libflash.so
	install -D $(WS_SPYKEE_BUILD_DIR)/flash.h $(STAGING_DIR)/include/flash.h
	install -D $(WS_SPYKEE_BUILD_DIR)/libwifi-scan.so $(STAGING_DIR)/usr/lib/libwifi-scan.so
	install -D $(WS_SPYKEE_BUILD_DIR)/libwifi-scan.so $(TARGET_DIR)/usr/lib/libwifi-scan.so
	install -D $(WS_SPYKEE_BUILD_DIR)/wifi-scan.h $(STAGING_DIR)/include/wifi-scan.h
	install -D $(WS_SPYKEE_BUILD_DIR)/robot.cfg $(TARGET_DIR)/etc/default.cfg
	install -D $(WS_SPYKEE_BUILD_DIR)/libcfg.so $(STAGING_DIR)/usr/lib/libcfg.so
	install -D $(WS_SPYKEE_BUILD_DIR)/libcfg.so $(TARGET_DIR)/usr/lib/libcfg.so
	install -D $(WS_SPYKEE_BUILD_DIR)/robot_status $(TARGET_DIR)/usr/bin/robot_status
	install -D $(WS_SPYKEE_BUILD_DIR)/cfg $(TARGET_DIR)/usr/bin/cfg 
	install -D $(WS_SPYKEE_BUILD_DIR)/cfg.h $(STAGING_DIR)/include/cfg.h
	install -D $(TOPDIR)/package/wavestorm/332.img $(TARGET_DIR)/etc/332.img
	install -D $(WS_SPYKEE_BUILD_DIR)/mnft_test $(TARGET_DIR)/usr/bin/mnft_test
	install -D $(WS_SPYKEE_BUILD_DIR)/analog $(TARGET_DIR)/usr/bin/analog
	install -D $(WS_SPYKEE_BUILD_DIR)/rb $(TARGET_DIR)/usr/bin/rb
	install -D $(WS_SPYKEE_BUILD_DIR)/cerberus $(TARGET_DIR)/usr/bin/cerberus
	install -D $(WS_SPYKEE_BUILD_DIR)/set_reg $(TARGET_DIR)/usr/bin/set_reg
	install -D $(WS_SPYKEE_BUILD_DIR)/get_reg $(TARGET_DIR)/usr/bin/get_reg
	install -D $(WS_SPYKEE_BUILD_DIR)/self_test $(TARGET_DIR)/usr/bin/self_test
	install -D $(WS_SPYKEE_BUILD_DIR)/spykee_prod_test $(TARGET_DIR)/usr/bin/spykee_prod_test
	install -D $(WS_SPYKEE_BUILD_DIR)/display_ir_leds $(TARGET_DIR)/usr/bin/display_ir_leds
	install -D $(WS_SPYKEE_BUILD_DIR)/robot_log $(TARGET_DIR)/usr/bin/robot_log


ws_spykee: wireless-tools $(TARGET_DIR)/usr/bin/set-leds

ws_spykee-dirclean:
	rm -rf $(WS_SPYKEE_BUILD_DIR)

#############################################################
#
# Toplevel Makefile options
#
#############################################################
ifeq ($(strip $(BR2_PACKAGE_WS_SPYKEE)),y)
TARGETS+=ws_spykee
endif
