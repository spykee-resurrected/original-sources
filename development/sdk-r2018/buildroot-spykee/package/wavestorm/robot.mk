#############################################################
#
# ROBOT 
#
#############################################################


WS_ROBOT_SRC:=$(TOPDIR)/package/wavestorm/robot
WS_ROBOT_BUILD_DIR:=$(BUILD_DIR)/wavestorm/robot

ifeq ($(strip $(BR2_WAVESTORM_DEBUG)),y)
SPYKEE_EXTRA_FLAGS="DO_DEBUG=y"
endif

$(WS_ROBOT_BUILD_DIR)/.unpacked:
	mkdir -p $(BUILD_DIR)/wavestorm
	cp -a $(WS_ROBOT_SRC) $(WS_ROBOT_BUILD_DIR)
	touch $(WS_ROBOT_BUILD_DIR)/.unpacked

$(WS_ROBOT_BUILD_DIR)/robot: $(WS_ROBOT_BUILD_DIR)/.unpacked
	$(MAKE) -C $(WS_ROBOT_BUILD_DIR) CROSS_COMPILE=$(STAGING_DIR)/bin/arm-linux- SOUND_DIR=\"/usr/share/robot/\" EMBEDDED="y" $(SPYKEE_EXTRA_FLAGS)

$(TARGET_DIR)/usr/bin/robot: $(WS_ROBOT_BUILD_DIR)/robot
	cp $(WS_ROBOT_BUILD_DIR)/robot $(TARGET_DIR)/usr/bin/
	cp $(WS_ROBOT_BUILD_DIR)/test_audio $(TARGET_DIR)/usr/bin/
	cp $(WS_ROBOT_BUILD_DIR)/audio_mixer $(TARGET_DIR)/usr/bin/
	cp $(WS_ROBOT_BUILD_DIR)/libnattrav.so $(STAGING_DIR)/usr/lib
	cp $(WS_ROBOT_BUILD_DIR)/libnattrav.so $(TARGET_DIR)/usr/lib
	mkdir -p $(TARGET_DIR)/usr/share/robot
	cp -a  $(WS_ROBOT_BUILD_DIR)/sounds $(TARGET_DIR)/usr/share/robot	

ws_robot: ws_spykee $(TARGET_DIR)/usr/bin/robot

ws_robot-dirclean:
	rm -rf $(WS_ROBOT_BUILD_DIR)

#############################################################
#
# Toplevel Makefile options
#
#############################################################
ifeq ($(strip $(BR2_PACKAGE_WS_ROBOT)),y)
TARGETS+=ws_robot
endif
