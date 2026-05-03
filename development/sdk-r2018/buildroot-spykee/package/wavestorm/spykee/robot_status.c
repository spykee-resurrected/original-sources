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

/* $Id: robot_status.c 1996 2008-07-09 16:47:23Z bagland $ */
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/time.h>
#include <unistd.h>
#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <errno.h>
#include <string.h>
#include <strings.h>

#include "Engine.h"
#include "Robot.h"
#include "misc.h"
#include "log.h"
#include "uart.h"
#include "misc_robot.h"

int main(int argc, char **argv) {
	int dest;
	TEngineMsg msg;
	int left, right;

	if (argc == 2 && !strcmp(argv[1], "ACTIVATE")) {
		msg.Type = MESSAGE_TYPE_ACTIVATE;
		msg.Value = 0;
		dest = DEST_ROBOT;
	} else if (argc == 2 && !strcmp(argv[1], "DEACTIVATE")) {
		msg.Type = MESSAGE_TYPE_DEACTIVATE;
		msg.Value = 0;
		dest = DEST_ROBOT;
	} else if (argc == 2 && !strcmp(argv[1], "BATTERY_CHARGED")) {
		msg.Type = MESSAGE_TYPE_BATTERY_CHARGED;
		msg.Value = 0;
		dest = DEST_ROBOT;
	} else if (argc == 2 && !strcmp(argv[1], "WATCHDOG")) {
		msg.Type = MESSAGE_TYPE_WATCHDOG;
		msg.Value = 0;
		dest = DEST_ROBOT;
	} else if (argc == 3 && !strcmp(argv[1], "BATTERY_LEVEL")) {
		int batt_level;
		if (is_integer(argv[2], -100, 100, &batt_level)) {
			fprintf(stderr, "Usage: %s BATTERY_LEVEL [0-100]\n", argv[0]);
			exit(1);
		}
		msg.Type = MESSAGE_TYPE_BATTERY_LEVEL;
		msg.Value = batt_level;
		dest = DEST_ROBOT;
	} else if (argc == 2 && !strcmp(argv[1], "BASE_NOT_FOUND")) {
		msg.Type = MESSAGE_TYPE_BASE_NOT_FOUND;
		msg.Value = 0;
		dest = DEST_ROBOT;
	} else if (argc == 2 && !strcmp(argv[1], "CHARGE_ON")) {
		msg.Type = MESSAGE_TYPE_CHARGE_ON;
		msg.Value = 0;
		dest = DEST_ROBOT;
	} else if (argc == 2 && !strcmp(argv[1], "CHARGE_OFF")) {
		msg.Type = MESSAGE_TYPE_CHARGE_OFF;
		msg.Value = 0;
		dest = DEST_ROBOT;
	} else if (argc == 3 && !strcmp(argv[1], "PLAY_SOUND")) {
		int sound_id;
		if (is_integer(argv[2], 0, 0, &sound_id)) {
			fprintf(stderr, "Usage: %s PLAY_SOUND [ID]\n", argv[0]);
			exit(1);
		}
		msg.Type = MESSAGE_TYPE_PLAY_SOUND;
		msg.Value = sound_id;
		dest = DEST_ROBOT;
	} else if ((argc == 2 && !strcmp(argv[1], "status")) || argc == 1) {
		msg.Type = MSG_STATUS;
		msg.Value = 0;
		dest = DEST_ANALOG;
	} else if (argc == 3 && !strcmp(argv[1], "charge")) {
		dest = DEST_ANALOG;
		msg.Type = MSG_CHARGE;
		if (!strcmp(argv[2], "on")) {
			msg.Value = 1;
		} else if (!strcmp(argv[2], "off")) {
			msg.Value = 0;
		} else {
			goto usage;
		}
	} else if (argc == 3 && !strcmp(argv[1], "ir_enable")) {
		msg.Type = MSG_IR_ENABLE;
		dest = DEST_ANALOG;
		if (!strcmp(argv[2], "on")) {
			msg.Value = 1;
		} else if (!strcmp(argv[2], "off")) {
			msg.Value = 0;
		} else {
			goto usage;
		}
	} else if (argc == 6 && !strcmp(argv[1], "motor") && !strcmp(argv[2], "left") && !strcmp(argv[4], "right") && !is_integer(argv[3], -100, 100, &left) && !is_integer(argv[5], -100, 100, &right)) {
		msg.Type = MESSAGE_TYPE_MOVE;
		msg.Value = ((left & 0xFFFF) << 16) | (right & 0xFFFF);
		dest = DEST_ANALOG;
	} else if (argc == 2) {
		msg.Value = 0;
		if (!strcmp("CHARGE_STOP", argv[1])) {
			dest = DEST_ANALOG;	
			msg.Type = MESSAGE_TYPE_CHARGE_STOP;
		} else if (!strcmp("BASE_FIND", argv[1])) {
			dest = DEST_ANALOG;
			msg.Type = MESSAGE_TYPE_BASE_FIND;
		} else if (!strcmp("BASE_FIND_CANCEL", argv[1])) {
			dest = DEST_ANALOG;
			msg.Type = MESSAGE_TYPE_BASE_FIND_CANCEL;
		} else if (!strcmp("UPDATE", argv[1])) {
			dest = DEST_ANALOG;
			msg.Type = MESSAGE_TYPE_UPDATE;
		} else if (!strcmp("BATTERY_OFF", argv[1])) {
			dest = DEST_ROBOT;
			msg.Type = MESSAGE_TYPE_BATTERY_OFF;	
		} else {
			goto usage;
		}
	} else {
		goto usage;
	}

	if (msg.Type == MSG_STATUS) {
		struct uart_status status;
		msg_send(msg.Type, msg.Value, dest, &status, sizeof(status));
		fprintf(stdout, "status:\nbatt: %f\nbase: %f\nleds: %x\ncharge: %s\nbutton: %s\n", status.v_batt, status.v_base, status.leds, status.charge ? "on" : "off", status.button ? "on" : "off");
		fprintf(stdout, "LF %s\n", (status.leds & 0x01) ? "on" : "off");
		fprintf(stdout, "LN %s\n", (status.leds & 0x02) ? "on" : "off");
		fprintf(stdout, "RN %s\n", (status.leds & 0x04) ? "on" : "off");
		fprintf(stdout, "RF %s\n", (status.leds & 0x08) ? "on" : "off");
	} else {
		msg_send(msg.Type, msg.Value, dest, NULL, 0);
	}
	return 0;
	
  usage:
	fprintf(stderr, "Usage: %s [status|charge [on|off]|motor|ir_enable [on|off]|DEACTIVATE|CHARGE_STOP|BASE_FIND|BASE_FIND_CANCEL|UPDATE|ACTIVATE|DEACTIVATE|BATTERY_CHARGED|BATTERY_LEVEL|BASE_NOT_FOUND|CHARGE_ON|CHARGE_OFF|BATTERY_OFF|PLAY_SOUND sound_id]\n", argv[0]);
	return -1;
}
