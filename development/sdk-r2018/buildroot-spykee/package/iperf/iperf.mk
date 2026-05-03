#############################################################
#
# iperf
#
#############################################################
http://dast.nlanr.net/Projects/Iperf2.0/iperf-2.0.2.tar.gz
IPERF_VER:=2.0.2
IPERF_SOURCE:=iperf-$(IPERF_VER).tar.gz
IPERF_SITE:=http://dast.nlanr.net/Projects/Iperf2.0/
IPERF_CAT:=$(ZCAT)
IPERF_DIR:=$(BUILD_DIR)/iperf-$(IPERF_VER)
IPERF_BINARY:=src/iperf
IPERF_TARGET_BINARY:=usr/bin/iperf

$(DL_DIR)/$(IPERF_SOURCE):
	 $(WGET) -P $(DL_DIR) $(IPERF_SITE)/$(IPERF_SOURCE)

iperf-source: $(DL_DIR)/$(IPERF_SOURCE)

$(IPERF_DIR)/.unpacked: $(DL_DIR)/$(IPERF_SOURCE)
	$(IPERF_CAT) $(DL_DIR)/$(IPERF_SOURCE) | tar -C $(BUILD_DIR) $(TAR_OPTIONS) -
	touch $(IPERF_DIR)/.unpacked

$(IPERF_DIR)/.configured: $(IPERF_DIR)/.unpacked
	(cd $(IPERF_DIR); rm -rf config.cache; \
		$(TARGET_CONFIGURE_OPTS) \
		CFLAGS="$(TARGET_CFLAGS)" \
		ac_cv_func_malloc_0_nonnull=yes \
		./configure \
		--target=$(GNU_TARGET_NAME) \
		--host=$(GNU_TARGET_NAME) \
		--build=$(GNU_HOST_NAME) \
		--prefix=/usr \
		--exec-prefix=/usr \
		--bindir=/usr/bin \
		--sbindir=/usr/sbin \
		--libdir=/lib \
		--libexecdir=/usr/lib \
		--sysconfdir=/etc \
		--datadir=/usr/share \
		--localstatedir=/var \
		--mandir=/usr/man \
		--infodir=/usr/info \
		$(DISABLE_NLS) \
		$(DISABLE_LARGEFILE) \
		--disable-rpath \
		--disable-dependency-tracking \
	);
	touch $(IPERF_DIR)/.configured

$(IPERF_DIR)/$(IPERF_BINARY): $(IPERF_DIR)/.configured
	$(MAKE) -C $(IPERF_DIR)
	rm -f $(TARGET_DIR)/$(IPERF_TARGET_BINARY)

$(TARGET_DIR)/$(IPERF_TARGET_BINARY): $(IPERF_DIR)/$(IPERF_BINARY)
	$(MAKE) DESTDIR=$(TARGET_DIR) CC=$(TARGET_CC) -C $(IPERF_DIR) install

iperf: $(TARGET_DIR)/$(IPERF_TARGET_BINARY)

iperf-clean:
	$(MAKE) DESTDIR=$(TARGET_DIR) CC=$(TARGET_CC) -C $(IPERF_DIR) uninstall
	-$(MAKE) -C $(IPERF_DIR) clean

iperf-dirclean:
	rm -rf $(IPERF_DIR)

#############################################################
#
# Toplevel Makefile options
#
#############################################################
ifeq ($(strip $(BR2_PACKAGE_IPERF)),y)
TARGETS+=iperf
endif
