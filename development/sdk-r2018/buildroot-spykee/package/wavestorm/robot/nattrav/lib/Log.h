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

#ifndef _INC_LOG_H_
#define _INC_LOG_H_

#include <stdio.h>
#include <stdarg.h>

#include <Types.h>

/* comment to compile with debugging info */
#ifdef DEBUG
#define DEBUG_LOG
#endif

/*
	macros:
	LOG is always defined
	LOG_DEBUG is used only in debugging compilation
*/
#define LOG(Log,...)	Log_DoLog(Log, __FILE__, __LINE__, (char*)__FUNCTION__, __VA_ARGS__)
#if defined(DEBUG_LOG)
  #define LOG_DEBUG(...)	LOG(NULL, __VA_ARGS__)
#else
  #define LOG_DEBUG(...)	
#endif


#ifndef LOG_TRACE
#ifdef __cplusplus
#define LOG_TRACE()			LOG_DEBUG("TRACE: %s()\n", __PRETTY_FUNCTION__)
#else
#define LOG_TRACE()			LOG_DEBUG("TRACE: %s()\n", __FUNCTION__)
#endif
#endif


typedef struct
{
	uint32	Mode;
	
	// file data
	char *	Filename;
	FILE *	File;
	int		FD;
	
	// presentation options
	int		Padding;
	
}TLog;


// flags for Log_SetMode
#define LOG_NONE		0x00000000
#define LOG_AUTO_FLUSH	0x00000001		// flush each line
#define LOG_SERIALIZE	0x00000002		// not implemented on linux
#define LOG_WRITE_LINE	0x00000004		// append '\n' at end

#define LOG_SHOW_DATE		0x00000100	// show precise date
#define LOG_SHOW_PID		0x00000200	// show pid, not really usefull
#define LOG_SHOW_FILE		0x00000400
#define LOG_SHOW_LINE		0x00000800
#define LOG_SHOW_FUNCTION	0x00001000


void	Log_SetDefault(TLog *Log);

void	Log_Reset(TLog *Log);
void	Log_SetMode(TLog *Log, uint32 Mode);
int		Log_SetFile(TLog *Log, FILE *File);
int		Log_SetFD(TLog *Log, int FD);

int		Log_DoLog(TLog *Log, char *Filename, int Line, char *Function, const char *Format, ...) __attribute__ ((format(printf, 5, 6)));

#endif
