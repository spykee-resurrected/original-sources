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

/* $Id: log-syslog.c 1097 2008-03-24 15:15:05Z bagland $ */
#include <unistd.h>
#include <stdio.h>
#include <time.h>
#include <errno.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <syslog.h>

#include "log-syslog.h"

/* do we log to stderr as well ? */
void log_init(int method, char *ident) {
	int option = LOG_PID;
	if (method == LOG_STDERR) {
		option |= LOG_PERROR;
	}

	openlog(ident, option, LOG_DAEMON);
}

#ifdef DEBUG
void log_debug(const char *format, ...) {
	va_list args;

	va_start(args, format);
	vsyslog(LOG_DEBUG, format, args);
	va_end(args);
}
#endif

void real_log_msg(const int level, const char *format, ...) {
	va_list args;

	va_start(args, format);
	vsyslog(level, format, args);
	va_end(args);
}

void real_log_perror(const int level, const char *format, ...) {
	char *str_err;
	char new_format[256];
	va_list args;

	str_err = strerror(errno);
	snprintf(new_format, 256, "%s: %s", format, str_err);

	va_start(args, format);
	vsyslog(level, new_format, args);
	va_end(args);
}
