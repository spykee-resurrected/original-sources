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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <Cfg.h>
#include <ConfigFile.h>
#include <Log.h>

#define CFG_FILE	"nvram.cfg"

static TConfiguration *Cfg = NULL;


int cfg_commit(void)
{
	if(Cfg)
		Config_Write(Cfg, CFG_FILE);
	
	return 0;
}


int cfg_init(void)
{
	if(!Cfg)
		Cfg = Config_Read(CFG_FILE);
	
	return 0;
}


/* key and val are 0-terminated strings */
int cfg_set(char *key, char *value)
{
	if(Cfg)
	{
		LOG_DEBUG("cfg set [%s] [%s]\n", key, value);
		Config_Set(Cfg, "", key, value);
	}
	return 0;
}


/* if key doesn't exist, return 0 */
int cfg_rm(char *key)
{
	if(Cfg)
	{
		LOG_DEBUG("cfg unset [%s]\n", key);
		Config_Unset(Cfg, "", key);
	}
	return 0;
}


/* return malloc'd value, NULL if not found */
char *cfg_get(char *key)
{
	if(Cfg)
	{
		char *Value = Config_Search(Cfg, "", key);
		LOG_DEBUG("cfg get [%s] => [%s]\n", key, Value);
		if(Value)
			return strdup(Value);
	}
	
	return NULL;
}


int cfg_dump(FILE *f)
{
	return 0;
}


int cfg_default(void)
{
	return 0;
}
