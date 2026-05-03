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

#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <fcntl.h>
#include <sys/stat.h>

#include "misc.h"
 
/* check if arg is a valid integer between beg and end, put the integer in value*/
/* if beg = end = 0, do not check range */
/* 0 => ok */
int is_integer(const char *arg, int beg, int end, int *value) {
	char *endptr;
	int val;

	if (arg == NULL || arg[0] == '\0') {
		return -1;
	}

	if (value != NULL) {
		val = *value = strtol(arg, &endptr, 0);
	} else {
		val = strtol(arg, &endptr, 0);
	}

	if (endptr[0] == 0 || endptr[0] == '\n') {	/* entire string is valid */
		if (beg != 0 || end != 0) {
			return !((val >= beg) && (val <= end));
		} else {
			return 0;
		}
	} else {					/* not valid */
		return -1;
	}
}


/* return 1 if value is a valid mac address */
int is_mac(char *value) {
	if (strlen(value) != 17) {
		return 0;
	}
	
	if (!isxdigit(value[0]) || !isxdigit(value[1]) || value[2] != ':' || !isxdigit(value[3]) || !isxdigit(value[4]) || value[5] != ':' || !isxdigit(value[6]) || !isxdigit(value[7]) || value[8] != ':' || !isxdigit(value[9]) || !isxdigit(value[10]) || value[11] != ':' || !isxdigit(value[12]) || !isxdigit(value[13]) || value[14] != ':' || !isxdigit(value[15]) || !isxdigit(value[16])) {
		return 0;
	}

	return 1;
}

/* Set the FD_CLOEXEC flag of desc if value is nonzero,
   or clear the flag if value is 0.
   Return 0 on success, or -1 on error with errno set. */
/* from glibc manual */ 
int set_cloexec_flag(int desc, int value) {
	int oldflags = fcntl (desc, F_GETFD, 0);
	
	/* If reading the flags failed, return error indication now. */
	if (oldflags < 0)
		return oldflags;
	/* Set just the flag we want to set. */
	if (value != 0) {
		oldflags |= FD_CLOEXEC;
	} else {
		oldflags &= ~FD_CLOEXEC;
	}
	/* Store modified flag word in the descriptor. */
	return fcntl (desc, F_SETFD, oldflags);
}

int set_nonblock_flag(int desc, int value) {
	int oldflags = fcntl (desc, F_GETFL, 0);
	
	/* If reading the flags failed, return error indication now. */
	if (oldflags < 0)
		return oldflags;
	/* Set just the flag we want to set. */
	if (value != 0) {
		oldflags |= O_NONBLOCK;
	} else {
		oldflags &= ~O_NONBLOCK;
	}
	/* Store modified flag word in the descriptor. */
	return fcntl (desc, F_SETFL, oldflags);
}
