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

/* $Id: log-syslog.h 1097 2008-03-24 15:15:05Z bagland $ */
#ifndef LOG_H_
#define LOG_H_

#include <syslog.h>

#define    LOG_STDERR 0
#define    LOG_SYSLG 1

/* */
void log_init(int method, char *ident);


/* by default, do not include LOG_DEBUG level messages */
#ifndef LOG_LEVEL
#define LOG_LEVEL LOG_INFO+1
#endif

#ifdef DEBUG
void log_debug(const char *format, ...) __attribute__ ((format(printf, 1, 2)));
#else
#define log_debug(args...)
#endif

#define log_msg(level, ...) do { if ((level) < (LOG_LEVEL)) real_log_msg(level, __VA_ARGS__); } while (0)
#define log_perror(level, ...) do { if ((level) < (LOG_LEVEL)) real_log_perror(level, __VA_ARGS__); } while (0)

void real_log_msg(const int level, const char *format, ...) __attribute__ ((format(printf, 2, 3)));
void real_log_perror(const int level, const char *format, ...) __attribute__ ((format(printf, 2, 3)));


#endif							/*LOG_H_ */
