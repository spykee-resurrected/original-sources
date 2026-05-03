#############################################################
#
# wpa supplicant
#
#############################################################


WPA_SUPPLICANT_SOURCE:=$(TOPDIR)/package/wpa_supplicant/wpa_supplicant-0.4.9-marvell
WPA_SUPPLICANT_BUILD_DIR=$(BUILD_DIR)/wpa_supplicant

$(WPA_SUPPLICANT_BUILD_DIR)/.unpacked:
	cp -a $(WPA_SUPPLICANT_SOURCE) $(WPA_SUPPLICANT_BUILD_DIR)
	touch $(WPA_SUPPLICANT_BUILD_DIR)/.unpacked

$(WPA_SUPPLICANT_BUILD_DIR)/wpa_supplicant: $(WPA_SUPPLICANT_BUILD_DIR)/.unpacked
	$(MAKE) -C $(WPA_SUPPLICANT_BUILD_DIR) \
		CC="$(TARGET_CC)"

$(TARGET_DIR)/sbin/wpa_supplicant: $(WPA_SUPPLICANT_BUILD_DIR)/wpa_supplicant
	cp $(WPA_SUPPLICANT_BUILD_DIR)/wpa_supplicant $(TARGET_DIR)/sbin/
	cp $(WPA_SUPPLICANT_BUILD_DIR)/wpa_cli $(TARGET_DIR)/sbin/

wpa_supplicant: $(TARGET_DIR)/sbin/wpa_supplicant

wpa_supplicant-source: $(DL_DIR)/$(WPA_SUPPLICANT_SOURCE)

wpa_supplicant-dirclean:
	rm -rf $(WPA_SUPPLICANT_BUILD_DIR)

#############################################################
#
# Toplevel Makefile options
#
#############################################################
ifeq ($(strip $(BR2_PACKAGE_WPA_SUPPLICANT)),y)
TARGETS+=wpa_supplicant
endif
