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

/* $Id: hwv.c 1890 2008-04-29 15:59:39Z bagland $ */
#include "cmds.h"
#include "misc.h"
#include "flash.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>

#include "cfg.h"

int hwv(int argc, char *argv[]) {
	if (argc != 3 && argc != 4) {
		goto usage;
	}
	
	if (!strncmp(argv[2], "get", sizeof("get"))) {
		printf("%s\n", cfg_static_get("hardware-version"));
	} else if (argc == 4 && !strncmp(argv[2], "set", sizeof("set"))) {
		cfg_static_set("hardware-version", argv[3]);
	} else {
		goto usage;	
	}
	
	return 0;

  usage:
	fprintf(stderr, "Usage: %s hardware-version [get|set version]\n", argv[0]);
	return -1;
}
