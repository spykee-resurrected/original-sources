#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>

#include <Types.h>

static struct timeval StartTV = {0};

uint32 GetTickCount(void)
{
	if(!StartTV.tv_sec)
	{
		gettimeofday(&StartTV, NULL);
		return 0;
	}
	else
	{
		struct timeval NowTV;
		uint32 Delay;
		
		gettimeofday(&NowTV, NULL);
		Delay = 1000 * (NowTV.tv_sec - StartTV.tv_sec) + (uint32)(((int)NowTV.tv_usec - (int)StartTV.tv_usec) / 1000);
		return Delay;
	}
}
