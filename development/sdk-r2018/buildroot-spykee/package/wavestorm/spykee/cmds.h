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

#ifndef CMDS_H_
#define CMDS_H_

/* $Id: joy.c 1202 2007-07-02 09:09:39Z bagland $ */

extern int test_leds(int argc, char *argv[]);
extern int start(int argc, char *argv[]);
extern int power(int argc, char *argv[]);
extern int camera(int argc, char *argv[]);
extern int motor(int argc, char *argv[]);
extern int motor2(int argc, char *argv[]);
extern int sound(int argc, char *argv[]);
extern int show_ir_leds(int argc, char *argv[]);
extern int charging_button(int argc, char *argv[]);
extern int micro(int argc, char *argv[]);
extern int connect_wifi(int argc, char *argv[]);
extern int mac(int argc, char *argv[]);
extern int serial(int argc, char *argv[]);
extern int charge(int argc, char *argv[]);
extern int hwv(int argc, char *argv[]);
extern int status(int argc, char *argv[]);
extern int charging_status(int argc, char *argv[]);
extern int speed_test(int argc, char *argv[]);

extern int play_freq(int fd_dsp, int freq, int duration);

#endif							/*LEDS_H_ */
