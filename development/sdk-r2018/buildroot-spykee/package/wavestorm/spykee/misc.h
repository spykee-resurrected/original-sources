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

#ifndef MISC_H_
#define MISC_H_


/* check if arg is a valid integer between beg and end, put the integer in value*/
/* if beg = end = 0, do not check range */
/* 0 => ok */
extern int is_integer(const char *arg, int beg, int end, int *value);

/* return 0 if value is a valid mac address */
extern int is_mac(char *value);


/* Set the FD_CLOEXEC flag of desc if value is nonzero,
   or clear the flag if value is 0.
   Return 0 on success, or -1 on error with errno set. */
/* from glibc manual */ 
int set_cloexec_flag (int desc, int value);

int set_nonblock_flag (int desc, int value);

#define msec_tv(_tv) ((_tv.tv_sec * 1000 + _tv.tv_usec/1000))

#endif							/*MISC_H_ */
