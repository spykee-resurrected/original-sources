#############################################################
#
# modules 
#
#############################################################


WS_EXTERNAL_KERNEL_DIR=$(TOPDIR)/build_arm_nofpu/linux-2.6.16.16-mv8618
WS_PROP_MODULES=$(TOPDIR)/package/wavestorm/proprietary_modules

ws_modules: 
	mkdir -p $(TARGET_DIR)/lib/modules/2.6.16.16-88w8xx8
	find $(WS_EXTERNAL_KERNEL_DIR) -name *.ko -exec cp {} $(TARGET_DIR)/lib/modules/2.6.16.16-88w8xx8 \;
	cp $(WS_PROP_MODULES)/wlandrv.ko $(WS_PROP_MODULES)/ov530.ko $(TARGET_DIR)/lib/modules/2.6.16.16-88w8xx8
	/sbin/depmod -b $(TARGET_DIR) 2.6.16.16-88w8xx8
	


#############################################################
#
# Toplevel Makefile options
#
#############################################################
ifeq ($(strip $(BR2_PACKAGE_WS_MODULES)),y)
TARGETS+=ws_modules
endif
