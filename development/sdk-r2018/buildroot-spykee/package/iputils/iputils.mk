#############################################################
#
# iputils ping
#
#############################################################
http://www.skbuff.net/iputils/iputils-s20070202.tar.bz2
IPUTILS_VER:=s20070202
IPUTILS_SOURCE:=iputils-$(IPUTILS_VER).tar.bz2
IPUTILS_SITE:=http://www.skbuff.net/iputils/
IPUTILS_DIR:=$(BUILD_DIR)/iputils-$(IPUTILS_VER)
IPUTILS_CAT:=$(BZCAT)
IPUTILS_BINARY:=ping

$(DL_DIR)/$(IPUTILS_SOURCE):
	$(WGET) -P $(DL_DIR) $(IPUTILS_SITE)$(IPUTILS_SOURCE)

iputils-source: $(DL_DIR)/$(IPUTILS_SOURCE)

$(IPUTILS_DIR)/.unpacked: $(DL_DIR)/$(IPUTILS_SOURCE)
	$(IPUTILS_CAT) $(DL_DIR)/$(IPUTILS_SOURCE) | tar -C $(BUILD_DIR) $(TAR_OPTIONS) -
	touch $(IPUTILS_DIR)/.unpacked

$(IPUTILS_DIR)/$(IPUTILS_BINARY): $(IPUTILS_DIR)/.unpacked
	$(MAKE) \
		-C $(IPUTILS_DIR) \
		CC="$(TARGET_CC)" \
		TARGETS="$(IPUTILS_BINARY)" \
		CFLAGS="$(TARGET_CFLAGS)"


$(TARGET_DIR)/sbin/$(IPUTILS_BINARY): $(IPUTILS_DIR)/$(IPUTILS_BINARY)
	install -Dc $(IPUTILS_DIR)/$(IPUTILS_BINARY) $(TARGET_DIR)/sbin/$(IPUTILS_BINARY)

iputils: $(TARGET_DIR)/sbin/$(IPUTILS_BINARY)

iputils-clean:
	rm -f $(TARGET_DIR)/$(IPUTILS_TARGET_BINARY)
	-$(MAKE) -C $(IPUTILS_DIR) clean

iputils-dirclean:
	rm -rf $(IPUTILS_DIR)
#############################################################
#
# Toplevel Makefile options
#
#############################################################
ifeq ($(strip $(BR2_PACKAGE_IPUTILS)),y)
TARGETS+=iputils
endif
