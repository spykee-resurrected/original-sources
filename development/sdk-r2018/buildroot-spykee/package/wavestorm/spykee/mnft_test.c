/*
 * Copyright (c) 2008 by WaveStorm SAS
 * 
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 */

/* $Id: joy.c 1202 2007-07-02 09:09:39Z bagland $ */
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/time.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <dirent.h>
#include <sys/ioctl.h>

#include "uart.h"
#include "misc.h"
#include "cmds.h"
#include "leds.h"
#include "log.h"


int main(int argc, char *argv[]) {

	if (argc < 2) {
		fprintf(stderr, "Usage: %s [leds|start|power|camera|motor|sound|check_settings|show_ir_leds|charging_button|microphone|connect|mac|charge|status|charging_status]\n", argv[0]);
		exit(1);
	}

	log_init(LOG_SYSLG, "mnft_test");

	system("killall cerberus 2>/dev/null");
    system("killall ledsd 2>/dev/null");
    system("killall robot 2>/dev/null");
    system("killall analog 2>/dev/null");

	if (!strcmp(argv[1], "leds")) {
		test_leds(argc, argv);
	} else if (!strcmp(argv[1], "start")) {
		start(argc, argv);
	} else if (!strcmp(argv[1], "power")) {
		power(argc, argv);
	} else if (!strcmp(argv[1], "camera")) {
		camera(argc, argv);
	} else if (!strcmp(argv[1], "motor")) {
		motor(argc, argv);
	} else if (!strcmp(argv[1], "motor2")) {
		motor2(argc, argv);
	} else if (!strcmp(argv[1], "sound")) {
		sound(argc, argv);
	} else if (!strcmp(argv[1], "show_ir_leds")) {
		show_ir_leds(argc, argv);
	} else if (!strcmp(argv[1], "charging_button")) {
		charging_button(argc, argv);
	} else if (!strcmp(argv[1], "microphone")) {
		micro(argc, argv);
	} else if (!strcmp(argv[1], "connect")) {
		connect_wifi(argc, argv);
	} else if (!strcmp(argv[1], "mac")) {
		mac(argc, argv);
	} else if (!strcmp(argv[1], "serial")) {
		serial(argc, argv);
	} else if (!strcmp(argv[1], "charge")) {
		charge(argc, argv);
	} else if (!strcmp(argv[1], "status")) {
		status(argc, argv);
	} else if (!strcmp(argv[1], "charging_status")) {
		charging_status(argc, argv);
	} else if (!strcmp(argv[1], "hardware-version")) {
		hwv(argc, argv); 
	} else if (!strcmp(argv[1], "speed-test")) {
		speed_test(argc, argv);
	} else {
		fprintf(stderr, "Usage: %s [leds|start|power|camera|motor|sound|sound2|check_settings|show_ir_leds|charging_button|microphone|connect|mac|charge|status|charging_status]\n", argv[0]);
	}

	return 0;
}
