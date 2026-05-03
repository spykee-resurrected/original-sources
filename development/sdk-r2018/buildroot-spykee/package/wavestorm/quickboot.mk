#############################################################
#
# modules 
#
#############################################################

QUICKBOOT_DIR=$(TOPDIR)/package/wavestorm/quickboot

quickboot: 
	cp $(QUICKBOOT_DIR)/dpm_script $(QUICKBOOT_DIR)/pm.sh $(TARGET_DIR)/etc
	cp $(QUICKBOOT_DIR)/quickboot.img $(TARGET_DIR)/bin

#############################################################
#
# Toplevel Makefile options
#
#############################################################
ifeq ($(strip $(BR2_PACKAGE_QUICKBOOT)),y)
TARGETS+=quickboot
endif
