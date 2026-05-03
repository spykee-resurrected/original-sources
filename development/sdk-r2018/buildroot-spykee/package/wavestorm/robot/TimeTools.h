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

#ifndef _INC_TIME_TOOLS_H_
#define _INC_TIME_TOOLS_H_

#include <time.h>

#include <Types.h>

typedef struct
{
	int Year;
	int Month;
	int Day;
	int Hour;
	int Minute;
	int Second;
	int Milliseconds;
	
}TTime;

// all times are expressed in UTC
void	Time_GetCurrentTime(TTime *Time);

uint32	Time_GetTick(void);
void	Time_Sleep(uint32 dwMilliseconds);

#define Time_GetTime()	((uint32)time(NULL))

// we suppose we missed 1 loop only
#define Time_GetRelativeTick(Now, Base)	((uint32)(((Now) < (Base)) ? (((uint32)0xffffffff) - (Base)) + (Now) : ((Now) - (Base))))
#define Time_GetRelativeTickCount(Now, Base)	Time_GetRelativeTick(Now, Base)

#endif
