#############################################################
#
# scripts 
#
#############################################################


WS_SCRIPTS_SRC:=$(TOPDIR)/package/wavestorm/scripts

ws_scripts: 
	mkdir -p $(TARGET_DIR)/etc/rc.d
	cp $(WS_SCRIPTS_SRC)/*.sh $(TARGET_DIR)/etc/rc.d
	cp $(WS_SCRIPTS_SRC)/c2 $(TARGET_DIR)/usr/bin

#############################################################
#
# Toplevel Makefile options
#
#############################################################
ifeq ($(strip $(BR2_PACKAGE_WS_SCRIPTS)),y)
TARGETS+=ws_scripts
endif
