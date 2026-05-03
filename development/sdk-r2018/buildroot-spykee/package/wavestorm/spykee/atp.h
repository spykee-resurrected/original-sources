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

/* $Id: atp.h 1825 2008-03-24 15:14:10Z bagland $ */
#ifndef AUTOPARKING_H_
#define AUTOPARKING_H_

#include "analog.h"

#define ATP_MOVE_FORWARD  0x01 
#define ATP_MOVE_BACKWARD 0x02
#define ATP_MOVE_RIGHT    0x04
#define ATP_MOVE_LEFT     0x08
#define ATP_MOVE_STILL    0x10

#define LED_LF       0x01
#define LED_LN       0x02
#define LED_RN       0x04
#define LED_RF       0x08

#define CODE_0000 0
#define CODE_000X (LED_RF)
#define CODE_00X0 (LED_RN)
#define CODE_00XX (LED_RF | LED_RN)
#define CODE_0X00 (LED_LN)
#define CODE_0X0X (LED_LN | LED_RF)
#define CODE_0XX0 (LED_LN | LED_RN)
#define CODE_0XXX (LED_LN | LED_RN | LED_RF)
#define CODE_X000 (LED_LF)
#define CODE_X00X (LED_RF | LED_LF)
#define CODE_X0X0 (LED_RN | LED_LF)
#define CODE_X0XX (LED_RF | LED_RN | LED_LF)
#define CODE_XX00 (LED_LN | LED_LF)
#define CODE_XX0X (LED_LN | LED_RF | LED_LF)
#define CODE_XXX0 (LED_LN | LED_RN | LED_LF)
#define CODE_XXXX (LED_LN | LED_RN | LED_RF | LED_LF)

#define at_left(leds)   ((leds == CODE_000X || leds == CODE_00X0 || leds == CODE_00XX || leds == CODE_0XXX || leds == CODE_X0XX))
#define at_right(leds)  ((leds == CODE_X000 || leds == CODE_0X00 || leds == CODE_XX00 || leds == CODE_XXX0 || leds == CODE_XX0X))
#define at_center(leds) ((leds == CODE_XXXX || leds == CODE_0XX0 || leds == CODE_X00X || leds == CODE_0X0X || leds == CODE_X0X0))

struct atp_state {
	/* The value of the led detection when we had the maximum intensity */
	unsigned int max_leds;
  	/* Previous detected non null led value */
	unsigned int last_leds;
	/* leds at n-1 */
	unsigned int prev_leds;
	/* How much cycle are we in this state */
	unsigned int timer;
	/* atp_go_forward state */
	/* last direction */
	int last_dir;
	int repeat;
	int leds_seen;
	int timeback;
	int delay;
	char proximity; /* 1 => near leds seen, slow down */
	float speed; /* start at 100%, decreased at each iteration */
};

extern struct atp_state atp;

extern int atp_init(struct state *);

extern int atp_search_signal(char *, struct state *);
extern int atp_back_to_signal(char *, struct state *);
extern int atp_go_forward(char *, struct state *);
			
#endif /*AUTOPARKING_H_*/
