# makefile for specific plateform
include Makefile.cfg

# general OS switches
ifeq ($(OS_TYPE),WIN32)
NET_LIBS += -lws2_32
BIN_EXT = .exe
DLIB_EXT = .dll
DEFS_FLAGS += -DWIN32
else
DLIB_EXT = .so
DEFS_FLAGS += -DLINUX
endif

ifneq ($(DO_DEBUG),)
DEFS_FLAGS += -DDEBUG
endif

# other flags
#DEFS_FLAGS += -DDEBUG -DMEMWATCH -DMEMWATCH_STDIO
#DEBUG_OBJ = diag/memwatch.o

# general commands
INCLUDES = -I. -Ilib -Idiag
CFLAGS = -Os -Wall $(DEFS_FLAGS)
ifeq ($(OS_TYPE),LINUX)
CFLAGS+= -fpic
endif
ifeq ($(CROSS_COMPILE),arm-linux-)
CFLAGS += -mtune=arm926ejs -march=armv5
endif

COMPILE = $(CC) $(CFLAGS) $(INCLUDES)
LDLAGS =
LINK = $(CC) $(LDLAGS)

# OS specific build
ifeq ($(OS_TYPE),LINUX)
# build connection_broker on Linux only
#BIN += connection_broker$(BIN_EXT)
endif
#BIN += NAT_TRAV_target$(BIN_EXT)
#BIN += NAT_TRAV_initiator$(BIN_EXT)
#BIN += libnattrav.o
BIN += libnattrav$(DLIB_EXT)

#TEST += test_nattrav$(BIN_EXT)


# Object groups
COMMON_OBJ += Comm.o
COMMON_OBJ += lib/TimeTools.o
COMMON_OBJ += lib/NetHelpers.o
COMMON_OBJ += lib/Log.o
COMMON_OBJ += lib/Strings.o
COMMON_OBJ += lib/Hash.o


SERVER_OBJ += ConnectionBroker.o
SERVER_OBJ += lib/ConfigFile.o
SERVER_OBJ += lib/CliParser.o 
SERVER_OBJ += $(COMMON_OBJ)


CLIENT_COMMON_OBJ += NatTravClient.o
CLIENT_COMMON_OBJ += Target.o
CLIENT_COMMON_OBJ += Traversal.o
CLIENT_COMMON_OBJ += PortForwarding.o
CLIENT_COMMON_OBJ += $(COMMON_OBJ)



default: $(BIN) $(TEST)

clean:
	@rm -f *.o *.pid *.tmp $(BIN) $(TEST) lib/*.o diag/*.o




####
# main binaries
#

connection_broker$(BIN_EXT): connection_broker.o $(SERVER_OBJ)
	$(LINK) -o $@.tmp $^
	mv -f $@.tmp $@


NAT_TRAV_target$(BIN_EXT): NAT_TRAV_target.o $(CLIENT_COMMON_OBJ)
	$(LINK) -o $@.tmp $^ $(NET_LIBS)
	mv -f $@.tmp $@


NAT_TRAV_initiator$(BIN_EXT): NAT_TRAV_initiator.o $(CLIENT_COMMON_OBJ)
	$(LINK) -o $@.tmp $^ $(NET_LIBS)
	mv -f $@.tmp $@


libnattrav.o: $(CLIENT_COMMON_OBJ)
	$(LD) -r -o $@ $^


libnattrav$(DLIB_EXT): libnattrav.c libnattrav.o
ifeq ($(OS_TYPE),LINUX)
	$(COMPILE) -shared -o $@ libnattrav.c libnattrav.o -fpic -Wl,--version-script=libnattrav.map
else
	$(COMPILE) -shared -o $@ libnattrav.c libnattrav.o -mwin32 $(NET_LIBS)
endif
	@$(STRIP) --strip-debug --strip-unneeded $@


test_nattrav$(BIN_EXT): test_nattrav.c lib/NetHelpers.o lib/CliParser.o lib/Log.o lib/TimeTools.o lib/Strings.o
	$(COMPILE) -o $@ $^ libnattrav$(DLIB_EXT) $(NET_LIBS)



####
# objects
#

%.o: %.c
	$(COMPILE) -o $@ -c $<

lib/%.o: lib/%.c
	$(COMPILE) -o $@ -c $<

diag/%.o: diag/%.c
	$(COMPILE) -o $@ -c $<
