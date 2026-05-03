CC = gcc
STRIP = strip
include Makefile.cfg

ifeq ($(EMBEDDED),y)
#strip in target_dir on buildroot, enable debugging symbols
STRIP=true
endif

ifneq ($(DO_DEBUG),)
DEFS_FLAGS += -DDEBUG
endif

DEFS_FLAGS += -D$(OS_TYPE)
DEFS_FLAGS += -DHAVE_VIDEO
DEFS_FLAGS += -DHAVE_SOUND

ifeq ($(EMBEDDED),y)
CFLAGS += -DEMBEDDED -g
endif

INCLUDES = -I.
ifeq ($(CROSS_COMPILE),arm-linux-)
CFLAGS += -mtune=arm926ejs -march=armv5 
endif
CFLAGS += -Os -Wall $(DEFS_FLAGS)
CFLAGS += -DSOUND_DIR=\"$(SOUND_DIR)\"
COMPILE = $(CC) $(CFLAGS) $(INCLUDES)
#LDFLAGS = -g -pg
LINK = $(CC) $(LDFLAGS)

ifeq ($(EMBEDDED),y)
SSL_LIB = -lssl -lcrypto
else
SSL_INC = -I../openssl/openssl-dev/include
SSL_LIB = ../openssl/openssl-dev/lib/libssl.a ../openssl/openssl-dev/lib/libcrypto.a
endif

ifeq ($(OS_TYPE),LINUX)
SSL_LIB += -ldl
else
SSL_LIB += -lgdi32
endif

ifeq ($(OS_TYPE),WIN32)
NET_LIBS += -lws2_32
BIN_EXT = .exe
endif

ROBOT_OBJ += NetHelpers.o
ROBOT_OBJ += Strings.o
ifeq ($(EMBEDDED),y)
ROBOT_OBJ += VideoDeviceOV530.o
else
ROBOT_OBJ += VideoDevice.o
endif
ROBOT_OBJ += log-syslog.o
ROBOT_OBJ += Discover.o
ROBOT_OBJ += Threads.o
ROBOT_OBJ += Accounts.o
ROBOT_OBJ += Protocol.o
ROBOT_OBJ += SoundEngine.o
ROBOT_OBJ += Audio.o
ROBOT_OBJ += MP3.o
ifneq ($(EMBEDDED),y)
ROBOT_OBJ += Cfg.o
ROBOT_OBJ += ConfigFile.o
endif
ROBOT_OBJ += Log.o
ROBOT_OBJ += SSL.o
ROBOT_OBJ += VFC.o
ROBOT_OBJ += CliParser.o
ROBOT_OBJ += SoundConvert.o
ROBOT_OBJ += TimeTools.o
ROBOT_OBJ += Robot.Music.o
ROBOT_OBJ += Robot.AudioCompressor.o
ROBOT_OBJ += MoveFilter.o
ROBOT_OBJ += FileSystem.o
ROBOT_OBJ += BitrateEstimator.o
ROBOT_OBJ += misc.o
ROBOT_OBJ += IPHelpers.o
ROBOT_OBJ += Robot.Connection.o

MP3PLAYER_OBJ += mp3player/Audio.o
MP3PLAYER_OBJ += mp3player/CliParser.o
MP3PLAYER_OBJ += mp3player/HTTPParser.o
MP3PLAYER_OBJ += mp3player/Log.o
MP3PLAYER_OBJ += mp3player/MP3.o
MP3PLAYER_OBJ += mp3player/NetHelpers.o
MP3PLAYER_OBJ += mp3player/Strings.o
MP3PLAYER_OBJ += mp3player/TimeTools.o
MP3PLAYER_OBJ += mp3player/FileSystem.o
MP3PLAYER_OBJ += mp3player/Threads.o
MP3PLAYER_OBJ += mp3player/SoundEngine.o


BIN += robot
BIN += audio_mixer
BIN += libnattrav.so
#BIN += mp3player/mp3player

TEST += test_video-device-ov51x
TEST += test_video-device-ov530
TEST += test_audio
#TEST += test_soundengine
TEST += test_engine
TEST += test_ssl
TEST += mp3toraw
#TEST += test_threads


.PHONY: nattrav

default: nattrav $(BIN) $(TEST)

clean:
	@rm -f mp3player/*.o *.o *.pid *.tmp $(BIN) $(TEST)
	@make -C nattrav OS_TYPE=LINUX clean


####
# main binaries
#

robot: robot.o $(ROBOT_OBJ) libnattrav.so
ifeq ($(EMBEDDED),y)
	$(LINK) -o $@ $^ $(SSL_LIB) -lpthread -lmad -lcfg -lflash -lwifi-scan -liw
else
	$(LINK) -o $@ $^ $(SSL_LIB) -lpthread -lmad
endif

	@$(STRIP) --strip-debug --strip-unneeded $@

robot.o: robot.c
	$(COMPILE) -o $@ -c $< $(SSL_INC)



mp3player/mp3player: mp3player/mp3player.o $(MP3PLAYER_OBJ)
	$(LINK) -o $@ $^ -lpthread -lmad

mp3player/mp3player.o: mp3player/mp3player.c
	$(CC) $(CFLAGS) -Imp3player -o $@ -c $<



audio_mixer: audio_mixer.o CliParser.o Strings.o misc.o
	$(LINK) -o $@ $^

audio_mixer.o: audio_mixer.c
	$(COMPILE) -o $@ -c $<



nattrav:
	@make -C nattrav OS_TYPE=LINUX CROSS_COMPILE=$(CROSS_COMPILE) DO_DEBUG=$(DO_DEBUG)


libnattrav.so: nattrav
	@cp -f nattrav/libnattrav.so .
	@$(STRIP) --strip-debug --strip-unneeded libnattrav.so


####
# test binaries
#

test_video-device-ov51x: test_video-device-ov51x.c VideoDevice.o Log.o TimeTools.o misc.o
	$(COMPILE) -o $@ $^

test_video-device-ov530: test_video-device-ov530.c Log.o TimeTools.o CliParser.o VFC.o VideoDeviceOV530.o log-syslog.o misc.o
	$(COMPILE) -o $@ $^
	@$(STRIP) --strip-debug --strip-unneeded $@

test_audio: test_audio.c Audio.o Threads.o CliParser.o Log.o TimeTools.o WavFile.o misc.o
	$(COMPILE) -o $@ $^ -lpthread

mp3toraw: mp3toraw.c Threads.o MP3.o Log.o TimeTools.o
	$(COMPILE) -o $@ $^ -lmad -lpthread

test_soundengine: test_soundengine.c Audio.o Threads.o SoundEngine.o Log.o TimeTools.o misc.o
	$(COMPILE) -o $@ $^ -lpthread

test_threads: test_threads.c Threads.o TimeTools.o Log.o
	$(COMPILE) -o $@ $^ -lpthread

test_engine: test_engine.c Strings.o CliParser.o NetHelpers.o Log.o TimeTools.o misc.o
	$(COMPILE) -o $@ $^

test_ssl: test_ssl.c SSL.o CliParser.o Strings.o Log.o NetHelpers.o TimeTools.o misc.o
	$(COMPILE) -o $@ $^ $(SSL_INC) $(SSL_LIB)


####
# objects
#

mp3player/%.o: mp3player/%.c
	$(CC) $(CFLAGS) -Imp3player -o $@ -c $<

%.o: %.c
	$(COMPILE) -o $@ -c $<


Protocol.o: Protocol.c
	$(COMPILE) -o $@ -c $< $(SSL_INC)

SSL.o: SSL.c
	$(COMPILE) -o $@ -c $< $(SSL_INC)

RemoteConnection.o: RemoteConnection.c
	$(COMPILE) -o $@ -c $< $(SSL_INC)
