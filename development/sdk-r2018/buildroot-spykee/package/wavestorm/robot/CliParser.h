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

#ifndef _INC_CLI_PARSER_H_
#define _INC_CLI_PARSER_H_

#define ARG_TYPE_NONE		0
#define ARG_TYPE_STRING		1	/* has argument of type string */
#define ARG_TYPE_INT		2	/* has argument of type int */
#define ARG_TYPE_FLAG		3	/* has no argument, but set MemArg to 1 if present, 0 if not */

typedef struct
{
	char *ShortTag;			/* -a */
	char *LongTag;			/* --argument */
	char *Description;		/* short description */
	char *TypicalValue;		/* file.dat | number | 17 */
	void *pMem;				/* pointer to memory receiver */
	int Type;
	int Required;
	
	int Set;				/* for internal usage */
}TParser_Arg;

typedef struct
{
	char *Command;
	int (*Function)(int nArgs, char **Args);
}TParser_Command;


// use in called functions:
//	0 failed
//	1 success
int Parser_GrabArgs(TParser_Arg *ArgParser, int nArgs, char **Args);

// use in main function
//	0 failed
//	1 success
int Parser_Exec(int nArgs, char **Args, TParser_Command *Commands);

// use to display usage in a no-command program
void Parser_NoCommandUsage(char *ProgName, TParser_Arg *ArgParser);


#define PARSER_MODE_NONE		0
#define PARSER_MODE_NODISPLAY	1

void Parser_SetMode(int Flags);

#endif
