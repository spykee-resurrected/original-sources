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


void	Time_GetCurrentTime(TTime *Time);	// in UTC
void	Time_GetLocalTime(TTime *Time);

// returned time is in UTC for Time_GetTime() and Time_GetTime64()
#define Time_GetTime()	((uint32)time(NULL))
uint64	Time_GetTime64(TTime *Time);

uint32	Time_GetTick(void);
uint32	Time_GetMicroTick(void);	// this function returns in less than 10µs, which should be taken in account
// we suppose we missed 1 loop only
#define Time_GetRelativeTick(Now, Base)	((uint32)(((Now) < (Base)) ? (((uint32)0xffffffff) - (Base)) + (Now) : ((Now) - (Base))))

void	Time_Sleep(uint32 dwMilliseconds);


#endif
