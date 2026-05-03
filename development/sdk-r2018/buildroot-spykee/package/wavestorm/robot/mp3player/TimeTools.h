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
uint64	Time_GetTime64(TTime *Time);

uint32	Time_GetTick(void);
void	Time_Sleep(uint32 dwMilliseconds);

uint32	Time_GetMicroTick(void);	// this function returns in less than 10µs, which should be taken in account
void	Time_MicroSleep(uint32 dwMicroSeconds);

#define Time_GetTime()	((uint32)time(NULL))

// we suppose we missed 1 loop only
#define Time_GetRelativeTick(Now, Base)	((uint32)(((Now) < (Base)) ? (((uint32)0xffffffff) - (Base)) + (Now) : ((Now) - (Base))))

#endif
