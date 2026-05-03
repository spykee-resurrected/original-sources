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

#ifndef ANALOG_H_
#define ANALOG_H_
/* $Id: analog.h 2005 2008-07-25 10:14:34Z bagland $ */

#include "uart.h"

#define ON_BASE          0x00000001
#define CHARGING         0x00000002
#define MOVING           0x00000004
#define LEAVING          0x00000008 /* short move on leaving base */
/* for autoparking */
#define ATP              0x00000010
#define ATP_SEARCH      (0x00000020 | ATP)
#define ATP_GO_BACK     (0x00000040 | ATP)
#define ATP_FORWARD     (0x00000080 | ATP)
#define ATP_NO_DET      (0x00000100 | ATP)
#define ATP_ALL         (ATP | ATP_SEARCH | ATP_GO_BACK | ATP_FORWARD | ATP_NO_DET)

extern int msg_leds(const char *msg);

struct state {
	int fd_uart;
	unsigned int state;
	unsigned int last_charge;
	unsigned int last_level;
	unsigned int t_leaving;
	unsigned int t_charge_done_base;
	unsigned int t_charge_done_full;
	unsigned int last_motor;
	int last_batt_level;
	struct uart_status status;
};

struct motor {
	unsigned char left;
	unsigned char right;
	unsigned char dir_left;
	unsigned char dir_right;
};

struct batt_alg {
	/* mininum base voltage -> 13v */
	float base_min;
	/* minimun batt voltage to consider interrupt on -> 0.5v */ 
	float batt_min;
	/* do not start charge if batt > -> 11v*/
	float batt_start_max;
	/* time in s between two charges on base -> 86400s */
	int t_his;
	/* low battery limit to trigger leds state -> 20 */
	int low_batt;
	/* minimun time between 2 charges */
	int t_delay;
	/* add delay if the battery recharge is over tihis value */
	int batt_level_max_cutoff;
};

#endif /*ANALOG_H_*/
