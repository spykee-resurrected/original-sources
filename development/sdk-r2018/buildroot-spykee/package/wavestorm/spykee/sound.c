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

#include "cmds.h"
#include "misc.h"

#include <math.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>


signed short buffer[16000];

int play_freq(int fd_dsp, int freq, int duration) {
	int i;

	for (i = 0 ; i < 16000 ; i++) {
		buffer[i] = (signed short) (sin(2 * 3.1415927 * freq * i / 16000.0) * 32767);
	}
	
	for(i=0 ; !duration || i < duration ; i++) {
		write(fd_dsp, buffer, sizeof(buffer));
	}
	
	return 0;
}

int freq_array[] = { 100, 500, 1000, 10000 };

int sound(int argc, char *argv[]) {
	int idx;
	int fd_dsp;

	if (argc != 3) {
		goto usage;
	}

	if (is_integer(argv[2], 0, sizeof(freq_array), &idx)) {
		goto usage;
	}

	fd_dsp = open("/dev/dsp", O_WRONLY);

	if (fd_dsp < 0) {
		printf("error opening /dev/dsp\n");
		return fd_dsp;
	}

	play_freq(fd_dsp, freq_array[idx], 0);
	
	close(fd_dsp);

  usage:
	fprintf(stderr, "Usage: %s sound [0|1|2]\n", argv[0]);
	return -1;
}
