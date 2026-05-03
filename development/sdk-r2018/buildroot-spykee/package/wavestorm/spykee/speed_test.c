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

/* $Id: speed_test.c 1990 2008-06-13 14:01:59Z bagland $ */

#include "cmds.h"
#include "log.h"
#include "misc.h"

#include <sys/time.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>

int speed_test(int argc, char *argv[]) {
	struct timeval debut, fin;
	int i,j, acc = 0;
	
	if (argc != 2) {
		goto usage;
	}
	
	gettimeofday(&debut, NULL);
	
	for(j=0;j<10;j++) {
		for(i=0; i < 1000000; i++) {
			acc += i;
		}
		for(i=0; i < 1000000; i++) {
			acc -= i;
		}
	}
	
	gettimeofday(&fin, NULL);
	
	fprintf(stdout, "%ld\n", msec_tv(fin)-msec_tv(debut));
	

	return 0;

  usage:
	fprintf(stderr, "Usage: %s speed_test\n", argv[0]);
	return -1;
}
