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

#ifndef _INC_STRINGS_H_
#define _INC_STRINGS_H_

#include <Types.h>

/* Macros */
#define REPLACE_ALLOCATED_STRING(sout,sin)	\
{						\
	if(sout)			\
		free(sout);		\
	sout = NULL;		\
	if(sin)				\
		sout = strdup(sin);	\
}

#define RESET_ALLOCATED_STRING(sout)	\
{					\
	if(sout)		\
		free(sout);	\
	sout = NULL;	\
}


/* base 64 */
BYTE *	String_Base64Encode(BYTE *String, int Size, int *ReturnSize);
BYTE *	String_Base64Decode(BYTE *String, int Size, int *ReturnSize);

/* url */
int		String_URLEncode(char *From, char *To, int Length);
int		String_URLDecode(char *From, char *To, int Length);

/* split */
char **	String_Split(char *String, char Separator, int *nResult);
void 	String_DestroySplitArray(char **Strings);

/* append */
typedef struct
{
	char *Buffer;
	int Size;
	int Pos;
}TAppendInfo;

int		String_AppendInit(char *Buffer, int Size, TAppendInfo *Info);
int		String_AppendString(TAppendInfo *Info, char *String);

/* check */
// set lString to -1 to test the whole string
int		String_IsDNSName(char *String, int lString);
int		String_IsAlphaNum(char *String, int lString);
int		String_IsAlpha(char *String, int lString);

int		String_CheckIP(char *String);
int		String_CheckFQDN(char *String);

int		String_IsNumber(char *String);
int		String_GetNumber(char *String, int *Number, int *nDigits);
char *	String_IntToString(int n, char *Buffer, int szBuffer);

// 1 if NULL or *(+1)==0
int		String_IsEmpty(char *String);

/* search */
char *	String_BinarySearch(char *Pattern, char *String, int StringSize);
int		String_Match(char *Wildcard, char *String);
int		String_IndexOf(char *String, char Character);
int		String_LastIndexOf(char *String, char Character);

/* clean */
/* MaxLength = 0 : automatic trim */
int		String_Trim(char *Line, int MaxLength);

/* path */
#ifndef MAX_PATH
	#ifdef PATH_MAX
		#define MAX_PATH PATH_MAX
	#else
		#define MAX_PATH 256
	#endif
#endif

#define MAX_DEPTH	32

/* comparison */
int		String_StartsWith(char *String, char *Needle);
int		String_StartsWithEx(char *String, char *Needle, char **pTrail);
int		String_EndsWith(char *String, char *Needle);

/* copy */
// if lString=0, full duplicate, else truncated duplicate
char *	String_Duplicate(char *String, int lString);

/* format */
// lString is required
int		String_IsBinary(char *String, int lString);
void	String_PrintBinary(FILE *File, unsigned char *String, int lString, int SymbolPerLine);

#endif
