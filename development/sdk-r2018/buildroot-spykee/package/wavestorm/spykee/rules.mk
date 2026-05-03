.PHONY: clean default all install strip strip-bin install-bin

Q = @

ifdef V
  Q = 
endif


all: default

define bin_template
obj_$(1)=$$(foreach object,$$(req_$(1)),$$(object))

$(1): $$(obj_$(1)) $$(headers)
	@echo compiling $$@
	$$(Q)$$(CC) -o $$@ $$(obj_$(1)) $(INCLUDES) $$(CFLAGS) $$(LDFLAGS) $$(LIBS) $$(LIBS_$(1))
	
install-$(1): strip-$(1)
	$$(Q)mkdir -p $$(dest_$(1))
	$$(Q)$$(CP) $(1) $$(dest_$(1))
	
strip-$(1): $(1)
	$$(Q)$$(STRIP) --strip-unneeded $(1)
endef

define lib_template
obj_$(1)=$$(foreach object,$$(req_$(1)),$$(object))

$(1): $$(obj_$(1)) $$(headers)
	@echo compiling $$@
	$$(Q)$$(CC) -fpic -shared -o $$@ $$(obj_$(1)) $(INCLUDES) $$(CFLAGS) -Wl,--version-script=$(1).map
	
install-$(1): strip-$(1)
	@mkdir -p $$(dest_$(1))
	$$(Q)$$(CP) $(1) $$(dest_$(1))
	
strip-$(1): $(1)
	$$(Q)$$(STRIP) --strip-unneeded $(1)
endef

default: $(LIB) $(BIN) 

strip: strip-bin strip-lib
install: install-bin install-lib
install-bin: $(foreach prog,$(BIN),install-$(prog))
install-lib: $(foreach lib,$(LIB),install-$(lib))

install-headers: $(public_headers)
	$(Q)mkdir -p $(dest_headers)
	$(Q)cp $(public_headers) $(dest_headers)

$(foreach prog,$(BIN),$(eval $(call bin_template,$(prog))))
$(foreach lib,$(LIB),$(eval $(call lib_template,$(lib))))

%.o: %.c $(headers)
	@echo compiling $(<F)
	$(Q)$(CC) -c $(CFLAGS) $(INCLUDES) $< -o $@

%.h:
	
clean:
	@rm -f *.o $(BIN) $(LIB) $(CLEAN_TARGET)
