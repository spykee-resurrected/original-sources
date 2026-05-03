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

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// getpid()
#include <sys/types.h>
#include <unistd.h>

#ifdef WIN32
#include <windows.h>
#endif

#include <Log.h>
#include <TimeTools.h>

#ifdef WIN32
static CRITICAL_SECTION CS = {0};
#endif
static TLog DefaultLog = {0, NULL, NULL, 1};
static int InitDone = 0;


static inline void Lock(void)
{
#ifdef WIN32
	EnterCriticalSection(&CS);
#endif
}


static inline void Unlock(void)
{
#ifdef WIN32
	LeaveCriticalSection(&CS);
#endif
}


static void Log_FastInit(void)
{
	DefaultLog.Mode = LOG_AUTO_FLUSH;
	DefaultLog.Filename = NULL;
	DefaultLog.File = stdout;
	DefaultLog.FD = 0;
	
#ifdef WIN32
	DefaultLog.Mode |= LOG_SERIALIZE;
	InitializeCriticalSection(&CS);
#endif
	
	InitDone = 1;
}


void Log_SetDefault(TLog *Log)
{
	Log_FastInit();
	
	if(Log)
	{
		memcpy(&DefaultLog, Log, sizeof(TLog));
	}
	else
	{
		DefaultLog.Mode = LOG_AUTO_FLUSH;
		DefaultLog.Filename = NULL;
		DefaultLog.File = stdout;
		DefaultLog.FD = 0;
	}
	
	InitDone = 1;
}


void Log_Reset(TLog *Log)
{
	if(Log)
	{
		memset(Log, 0, sizeof(TLog));
		Log->FD = -1;
	}
}


void Log_SetMode(TLog *Log, uint32 Mode)
{
	if(Log)
		Log->Mode = Mode;
}


int Log_SetFile(TLog *Log, FILE *File)
{
	if(!Log || !File)
		return 0;
	
	Log->FD = -1;
	Log->Filename = NULL;
	Log->File = File;
	
	return 1;
}


int Log_SetFD(TLog *Log, int FD)
{
	if(!Log || FD < 0)
		return 0;
	
	Log->FD = FD;
	Log->Filename = NULL;
	Log->File = fdopen(FD, "w");
	
	return 1;
}


int Log_DoLog(TLog *Log, char *Filename, int Line, char *Function, const char *Format, ...)
{
	char Prefix[256];
	va_list arg;
	int Done, lPrefix;
	
	
	if(!Log)
	{
		if(!InitDone)
			Log_FastInit();
		Log = &DefaultLog;
	}
	
	lPrefix = 0;
	Prefix[0] = 0;
	
	
	if(Log->Mode & LOG_SHOW_DATE)
	{
		char TimeString[24];
		TTime Time;
		
		Time_GetCurrentTime(&Time);
		snprintf(TimeString, sizeof(TimeString), "%4d/%2d/%2d %2d:%2d:%2d.%03d", Time.Year, Time.Month, Time.Day, Time.Hour, Time.Minute, Time.Second, Time.Milliseconds);
		
		if(TimeString[5] == ' ')
			TimeString[5] = '0';
		if(TimeString[8] == ' ')
			TimeString[8] = '0';
		
		if(TimeString[11] == ' ')
			TimeString[11] = '0';
		if(TimeString[14] == ' ')
			TimeString[14] = '0';
		if(TimeString[17] == ' ')
			TimeString[17] = '0';
		
		lPrefix += snprintf(Prefix + lPrefix, sizeof(Prefix) - lPrefix - 1, "%s:", TimeString);
	}
	
	if(Log->Mode & LOG_SHOW_PID)
	{
		lPrefix += snprintf(Prefix + lPrefix, sizeof(Prefix) - lPrefix - 1, "%d:", getpid());
	}
	
	if(Log->Mode & LOG_SHOW_FILE)
	{
		if(Filename)
			lPrefix += snprintf(Prefix + lPrefix, sizeof(Prefix) - lPrefix - 1, "%s:", Filename);
		else
			lPrefix += snprintf(Prefix + lPrefix, sizeof(Prefix) - lPrefix - 1, "-:");
	}
	
	if(Log->Mode & LOG_SHOW_LINE)
	{
		lPrefix += snprintf(Prefix + lPrefix, sizeof(Prefix) - lPrefix - 1, "%d:", Line);
	}
	
	if(Log->Mode & LOG_SHOW_FUNCTION)
	{
		if(Function)
			lPrefix += snprintf(Prefix + lPrefix, sizeof(Prefix) - lPrefix - 1, "%s():", Function);
		else
			lPrefix += snprintf(Prefix + lPrefix, sizeof(Prefix) - lPrefix - 1, "-:");
	}
	
	
	// add padding
	if(Log->Padding > lPrefix)
	{
		int lPadding = Log->Padding - lPrefix;
		
		if(lPadding >= sizeof(Prefix) - lPrefix)
			lPadding = sizeof(Prefix) - lPrefix - 1;
		
		memset(Prefix + lPrefix, ' ', lPadding);
		lPrefix += lPadding;
		Prefix[lPrefix] = 0;
	}
	
	if(Log->Mode & LOG_SERIALIZE)
		Lock();
	
	if(lPrefix)
		fprintf(Log->File, "%s  ", Prefix);
	
	va_start(arg, Format);
	Done = vfprintf(Log->File, Format, arg);
	va_end(arg);
	
	if(Log->Mode & LOG_WRITE_LINE)
		fprintf(Log->File, "\n");
	
	if(Log->Mode & LOG_AUTO_FLUSH)
		fflush(Log->File);
	
	if(Log->Mode & LOG_SERIALIZE)
		Unlock();
	
	return Done;
}
