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

/* $Id: leds.h 1825 2008-03-24 15:14:10Z bagland $ */
#ifndef LEDS_H_
#define LEDS_H_

extern int init_led(void);
extern void do_led(int led, int state);
extern int open_led(void);

#define LED_ON     0x3
#define LED_OFF    0x1
#define LED_BLINK  0x6

#endif							/*LEDS_H_ */
