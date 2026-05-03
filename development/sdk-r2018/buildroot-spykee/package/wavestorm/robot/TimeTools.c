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

#ifdef WIN32
#include <windows.h>
#else
#include <time.h>
#include <sys/time.h>
#include <unistd.h>
#include <errno.h>
#endif

#include <TimeTools.h>
#include <Log.h>


#ifdef WIN32
static uint32 dwStartTick = 0;
static uint64 qwTicksPerMusec = 0;
static uint64 qwStartSmallTick = 0;
#else
static struct timeval StartTV = {0};
static struct timeval StartMicroTV = {0};
#endif


void Time_GetCurrentTime(TTime *Time)
{
#ifdef WIN32
	SYSTEMTIME LocalTime;
	
	if(!Time)
		return;
	
	GetSystemTime(&LocalTime);
	Time->Year = LocalTime.wYear;
	Time->Month = LocalTime.wMonth;
	Time->Day = LocalTime.wDay;
	Time->Hour = LocalTime.wHour;
	Time->Minute = LocalTime.wMinute;
	Time->Second = LocalTime.wSecond;
	Time->Milliseconds = LocalTime.wMilliseconds;
#else
	struct timeval LocalTimeTV;
	struct tm LocalTimeTM;
	
	if(!Time)
		return;
	
	gettimeofday(&LocalTimeTV, NULL);
	gmtime_r(&LocalTimeTV.tv_sec, &LocalTimeTM);
	
	Time->Year = LocalTimeTM.tm_year + 1900;
	Time->Month = LocalTimeTM.tm_mon + 1;
	Time->Day = LocalTimeTM.tm_mday;
	Time->Hour = LocalTimeTM.tm_hour;
	Time->Minute = LocalTimeTM.tm_min;
	Time->Second = LocalTimeTM.tm_sec;
	Time->Milliseconds = LocalTimeTV.tv_usec / 1000;
#endif
}


uint32 Time_GetTick(void)
{
#ifdef WIN32
	if(!dwStartTick)
	{
		dwStartTick = GetTickCount();
		return 0;
	}
	return Time_GetRelativeTick(GetTickCount(), dwStartTick);
#else
	if(!StartTV.tv_sec)
	{
		gettimeofday(&StartTV, NULL);
		return 0;
	}
	else
	{
		struct timeval NowTV;
		uint32 dwDelay;
		
		gettimeofday(&NowTV, NULL);
		dwDelay = 1000 * (NowTV.tv_sec - StartTV.tv_sec) + (uint32)(NowTV.tv_usec / 1000) - (uint32)(StartTV.tv_usec / 1000);
		return dwDelay;
	}
#endif
}


void Time_Sleep(uint32 dwMilliseconds)
{
#ifdef WIN32
	Sleep(dwMilliseconds);
#else
	//usleep(dwMilliseconds * 1000);
	/*
	struct timespec {
		time_t tv_sec;        // seconds
		long   tv_nsec;       // nanoseconds
	};
	*/
	struct timespec TV, TVLeft;
	
	TV.tv_sec = (time_t)(dwMilliseconds / 1000);
	TV.tv_nsec = (dwMilliseconds % 1000) * 1000 * 1000;
	
_again_:
	if(nanosleep(&TV, &TVLeft) == -1)
	{
		if(errno == EINTR)
		{
			memcpy(&TV, &TVLeft, sizeof(struct timespec));
			goto _again_;
		}
	}
#endif
}
