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

#ifndef LIB_CFG_H_
#define LIB_CFG_H_

#include <stdio.h>

/* 0 => ok, else error */
int cfg_commit(void);
int cfg_init(void);
/* key and val are 0-terminated strings */
int cfg_set(char *key, char *value);
/* if key doesn't exist, return 0 */
int cfg_rm(char *key);

/* return malloc'd value, NULL if not found */
char *cfg_get(char *key);

int cfg_dump(FILE * f);

int cfg_default(void);

int cfg_check(void);


/* key and val are 0-terminated strings */
int cfg_static_set(char *key, char *value);
/* if key doesn't exist, return 0 */
int cfg_static_rm(char *key);
/* return malloc'd value, NULL if not found */
char *cfg_static_get(char *key);

/* try to update from previous version */
int cfg_static_try_update(void);

int cfg_static_show(FILE *f);

int cfg_set_mac(char *);
char *cfg_get_mac(void);

#endif							/*LIB_CFG_H_ */
