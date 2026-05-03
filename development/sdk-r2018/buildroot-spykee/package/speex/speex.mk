#############################################################
#
# speex
#
#############################################################
SPEEX_VER:=1.2beta2
SPEEX_SOURCE:=speex-$(SPEEX_VER).tar.gz
SPEEX_SITE:=http://downloads.us.xiph.org/releases/speex
SPEEX_CAT:=$(ZCAT)
SPEEX_DIR:=$(BUILD_DIR)/speex-$(SPEEX_VER)

$(DL_DIR)/$(SPEEX_SOURCE):
	 $(WGET) -P $(DL_DIR) $(SPEEX_SITE)/$(SPEEX_SOURCE)

speex-source: $(DL_DIR)/$(SPEEX_SOURCE)

$(SPEEX_DIR)/.unpacked: $(DL_DIR)/$(SPEEX_SOURCE)
	$(SPEEX_CAT) $(DL_DIR)/$(SPEEX_SOURCE) | tar -C $(BUILD_DIR) $(TAR_OPTIONS) -
	toolchain/patch-kernel.sh $(SPEEX_DIR) package/speex speex\*.patch
	$(CONFIG_UPDATE) $(SPEEX_DIR)
	touch $(SPEEX_DIR)/.unpacked

$(SPEEX_DIR)/.configured: $(SPEEX_DIR)/.unpacked
	(cd $(SPEEX_DIR); rm -rf config.cache; \
		$(TARGET_CONFIGURE_OPTS) \
		CFLAGS="-O3 -pipe -mtune=arm926ejs  $(BR2_SPEEX_CFLAGS)" \
		./configure \
		--target=$(REAL_GNU_TARGET_NAME) \
		--host=$(REAL_GNU_TARGET_NAME) \
		--build=$(GNU_HOST_NAME) \
		--prefix=/ \
		--sysconfdir=/etc \
		--datadir=/usr/share \
		--localstatedir=/var \
		--disable-oggtest \
		--enable-arm5e-asm \
		--enable-fixed-point \
	);
	touch $(SPEEX_DIR)/.configured

$(SPEEX_DIR)/libspeex/libspeex.la: $(SPEEX_DIR)/.configured
	$(MAKE) CC=$(TARGET_CC) -C $(SPEEX_DIR)


$(STAGING_DIR)/usr/lib/libspeex.so.1.4.0: $(SPEEX_DIR)/libspeex/libspeex.la
	$(MAKE) DESTDIR=$(STAGING_DIR) -C $(SPEEX_DIR) install

$(TARGET_DIR)/usr/lib/libspeex.so.1.4.0: $(STAGING_DIR)/usr/lib/libspeex.so.1.4.0
	install  $(STAGING_DIR)/usr/lib/libspeex.so.1.4.0  $(TARGET_DIR)/usr/lib/libspeex.so.1.4.0

speex: uclibc $(TARGET_DIR)/usr/lib/libspeex.so.1.4.0

speex-clean: 
	$(MAKE) -C $(SPEEX_DIR) clean

speex-dirclean: 
	rm -rf $(SPEEX_DIR) 


#############################################################
#
# Toplevel Makefile options
#
#############################################################
ifeq ($(strip $(BR2_PACKAGE_SPEEX)),y)
TARGETS+=speex
endif
