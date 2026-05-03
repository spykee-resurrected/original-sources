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

/* $Id: set-leds.c 1825 2008-03-24 15:14:10Z bagland $ */
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>

#include <asm/arch/gpio.h>
#include "misc.h"


int main(int argc, const char *argv[]) {
	int fd;
	struct gpio_ioctl_io g_io;
	int state, led;

	if (argc != 3) {
		printf("usage:\n%s [0-3] [0-1]\n", argv[0]);
		return 1;
	}

	if (is_integer(argv[1], 0, 3, &led) || is_integer(argv[2], 0, 1, &state)) {
		printf("usage:\n%s [0-3] [0-1]\n", argv[0]);
		return 1;
	}

	fd = open("/dev/gpio", O_RDONLY);
	if (fd == -1) {
		perror("can't open /dev/gpio");
		return 1;
	}

	g_io.pin = led;
	g_io.state = state;
	ioctl(fd, GPIO_IOC_SIO, &g_io);

	return 0;
}
