# $Id: Makefile 1990 2008-06-13 14:01:59Z bagland $

CROSS_COMPILE=
CC=$(CROSS_COMPILE)gcc
LD=$(CROSS_COMPILE)ld
STRIP=$(CROSS_COMPILE)strip
AR=$(CROSS_COMPILE)ar
BISON=bison
FLEX=flex
CP=cp

CFLAGS += -Wall -fpic -g
ifneq ($(EMBEDDED),)
	CFLAGS += -DEMBEDDED
endif

ifneq ($(DO_DEBUG),)
  	CFLAGS += -DDEBUG -DLOG_LEVEL=8
else
  	ifneq ($(LOG_LEVEL),)
    	CFLAGS += -DLOG_LEVEL=$(LOG_LEVEL)
  	endif
endif


ifneq ($(strip $(MTD_DEVICE)),)
	CFLAGS += -DCONFIG_MTD_DEVICE=\"$(MTD_DEVICE)\"
endif

LDFLAGS = -L.
INCLUDES = -I. 

LIBS =

BIN = ledsd msg_leds cfg mnft_test wifi-scan mic_fft spykee_prod_test
BIN += analog cerberus
BIN += get_reg set_reg
BIN += robot_status
BIN += display_ir_leds
BIN += self_test
BIN += robot_log
BIN += safety
ifeq ($(EMBEDDED), y)
BIN += set-leds rb
endif

LIB = libflash.so libcfg.so libwifi-scan.so

public_headers=
headers=$(shell ls *.h)
dest_headers=$(DESTDIR)/include/

req_set-leds = set-leds.o misc.o
req_cerberus = cerberus.o log.o misc.o
LIBS_ledsd = -lfl
req_ledsd = parser.o log.o ledsd.o leds.o misc.o
req_msg_leds = msg_leds.o
req_analog = analog.o uart.o log.o batterie/batterie.o atp.o misc.o batt_level.o misc_robot.o
LIBS_analog = -lm -lcfg -lflash
LIBS_cfg = -lcfg -lflash 
req_cfg = cfg.o log.o
LIBS_mnft_test=-lm -lflash -lcfg
req_mnft_test=mnft_test.o uart.o leds.o misc.o start.o power.o camera.o motor.o sound.o show_ir_leds.o micro.o connect_wifi.o mac.o charging_button.o log.o charge.o status.o charging_status.o serial.o hwv.o mic/mic.o mic/fftmisc.o mic/fourierf.o motor2.o speed_test.o
LIBS_wifi-scan = -lcfg -lflash -liw
req_wifi-scan=wifi-scan.o libwifi-scan.so libcfg.so libflash.so 
req_robot_status=robot_status.o log.o misc.o misc_robot.o
req_rb=rb.o log.o misc.o misc_robot.o
LIBS_rb=-lcfg -lflash
req_get_reg=get_reg.o
req_set_reg=set_reg.o
req_mic_fft=mic/main.o mic/mic.o mic/fftmisc.o mic/fourierf.o
LIBS_mic_fft=-lm
req_self_test=self_test.o uart.o log.o leds.o misc.o sound.o
LIBS_self_test=-lcfg -lflash -lm
req_spykee_prod_test=spykee_prod_test.o misc.o log.o misc_robot.o
LIBS_spykee_prod_test=-lcfg -lflash
req_display_ir_leds=display_ir_leds.o leds.o log.o uart.o misc.o
req_libflash.so = libflash.o log.o
req_libcfg.so = libcfg.o misc.o log.o
req_libwifi-scan.so=libwifi-scan.o misc.o log.o
req_robot_log = robot_log.o
req_safety = safety.o log.o misc.o

CLEAN_TARGET += seq.tab.h seq.lex.c seq.tab.c batterie/batterie.o mic/*o

include rules.mk

parser.o: seq.tab.o seq.lex.o
	$(Q)$(LD) -r -o parser.o seq.lex.o seq.tab.o

seq.tab.c: seq.y
	@echo "Generating parser"
	$(Q)$(BISON) -oseq.tab.c -t -d seq.y	

seq.lex.c: seq.l
	@echo "Generating lexer"
	$(Q)$(FLEX) -oseq.lex.c seq.l
	
