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

#ifndef _INC_CONFIG_FILE_H_
#define _INC_CONFIG_FILE_H_

typedef struct
{
	char *	Name;
	char *	Value;
}TAttribute;

typedef struct
{
	char *			Name;
	int				nAttributes;
	TAttribute **	Attributes;
}TSection;

typedef struct
{
	int			nSections;
	TSection **	Sections;
}TConfiguration;


void				Config_Free(TConfiguration *Config);
TConfiguration *	Config_ReadFromMemory(char * Memory);
TConfiguration *	Config_Read(char *Filename);

/*
	Config_Search:
		if Section is NULL, search on all section
		if Section is "", search on the first (unnammed) section
*/

char *				Config_Search(TConfiguration *Config, char *Section, char *Attribute);

/*
	Config_SearchEx:
		use Config_SearchEx(..., n) to get the n-th occurency of any attribute
*/

char *				Config_SearchEx(TConfiguration *Config, char *Section, char *Attribute, int ID);

/* Config_Set/Unset works only on the first occurency of an attribute */
int					Config_Set(TConfiguration *Config, char *Section, char *Attribute, char *Value);
void				Config_Unset(TConfiguration *Config, char *Section, char *Attribute);


int					Config_Write(TConfiguration *Config, char *Filename);

/*
	Config_Translate:
		do variable translation
		assignation:	$MyVar = some string
		usage:			Param = ${MyVar}-v1.0
*/

int					Config_Translate(TConfiguration *Config);


void				Config_Dump(TConfiguration *Config);

TSection *			Config_FindSection(TConfiguration *Config, char *Name);
char *				Config_FindInSection(TSection *pSection, char *Attribute);


#endif
