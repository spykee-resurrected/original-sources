#############################################################
#
# ws-version 
#
#############################################################


ws_version: 
	echo "Version: " "$(shell svnversion $(TOPDIR))" >$(TARGET_DIR)/etc/release-version
	echo "Built on:" "$(shell date)" >> $(TARGET_DIR)/etc/release-version

#############################################################
#
# Toplevel Makefile options
#
#############################################################
ifeq ($(strip $(BR2_PACKAGE_WS_VERSION)),y)
TARGETS+=ws_version
endif
