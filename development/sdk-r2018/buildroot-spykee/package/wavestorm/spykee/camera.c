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

/* $Id: camera.c 1879 2008-04-24 11:33:35Z bagland $ */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <dirent.h>
#include <errno.h>

#include "cmds.h"


#define OV530_VENDOR  0x05a9
#define OV530_PRODUCT 0x4519

int camera_plugged(void);

int camera(int argc, char *argv[]) {
	if (camera_plugged()) {
		printf("camera plugged\n");
	} else {
		printf("camera unplugged\n");
	}

	return 0;
}

int camera_plugged(void) {
	DIR *dir;
	struct dirent *dirent;
	char filename[256];
	int fd;
	char buf_int[32];
	int idVendor, idProduct;

	dir = opendir("/sys/bus/usb/devices");
	if (dir == NULL)
		return 0;

	while ((dirent = readdir(dir)) != NULL) {
		snprintf(filename, 256, "/sys/bus/usb/devices/%s/idVendor", dirent->d_name);
		if ((fd = open(filename, O_RDONLY)) == -1) {
			continue;
		}
		if (read(fd, buf_int, sizeof(buf_int)) == -1) {
			goto while_err;
		}
		errno = 0;
		idVendor = strtol(buf_int, NULL, 16);
		if (errno != 0) {
			goto while_err;
		}
		close(fd);
		snprintf(filename, 256, "/sys/bus/usb/devices/%s/idProduct", dirent->d_name);
		if ((fd = open(filename, O_RDONLY)) == -1) {
			continue;
		}
		if (read(fd, buf_int, sizeof(buf_int)) == -1) {
			goto while_err;
		}
		errno = 0;
		idProduct = strtol(buf_int, NULL, 16);
		if (errno != 0) {
			goto while_err;
		}
		if (idVendor == OV530_VENDOR && idProduct == OV530_PRODUCT) {
			close(fd);
			return 1;
		}
	  while_err:
		close(fd);
	}

	return 0;
}
