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

#include <pthread.h>

#include <Threads.h>
#include <TimeTools.h>


// this function does not use DoStop
int ThreadFunction0(void *pThread, void *Data)
{
	int Arg = *((int*)Data);
	int ThreadID = (int)GetCurrentThreadId();
	
	
	printf("%08d: starting thread\n", ThreadID);
	
	printf("%08d: sleeping for %d ms\n", ThreadID, Arg);
	Time_Sleep(Arg);
	
	printf("%08d: stopping thread\n", ThreadID);
	
	return Arg;
}


int ThreadFunction1(void *pThread, void *Data)
{
	int Arg = *((int*)Data);
	int ThreadID = (int)GetCurrentThreadId();
	int SleepDelta = 10;
	int SleepLeft = Arg;
	
	printf("%08d: starting thread\n", ThreadID);
	
	while(1)
	{
		if(Thread_Slave_GetCloseEvent(pThread))
			break;
		
		//printf("%08d: sleeping for %d ms\n", ThreadID, SleepDelta);
		Time_Sleep(SleepDelta);
		
		SleepLeft -= SleepDelta;
		if(SleepLeft < 0)
			break;
	}
	
	printf("%08d: stopping thread\n", ThreadID);
	
	return SleepLeft;
}


#define THREAD_NUMBER	1000
#define SLEEP_TIME		5000


static inline DWORD GetRelativeTickCount(DWORD Now, DWORD Base)
{
	if(Now < Base)	// we suppose we missed 1 loop only
		return (((DWORD)0xffffffff) - Base) + Now;
	return (Now - Base);
}


int main(void)
{
	int Arg;
	void *pThread0, *pThread1, *pThread2;
	int ExitCode;
	void **Threads;
	int i, n;
	DWORD dwStart;
	
	//Arg = (int)(GetTickCount() & 0x000000ff);
	Arg = 2500;
	
	
	// fastest use
_again_:
	
	printf("parent: new thread\n");
	pThread0 = Thread_Master_Open(ThreadFunction1, (void*)&Arg);
	if(pThread0)
	{
		Thread_Master_SetCloseEvent(pThread0);
		Thread_Master_WaitThreadTermination(pThread0, 0, 1);
		ExitCode = Thread_Master_Close(pThread0);
		printf("parent: exit code: %d\n", ExitCode);
	}
	
	goto _again_;
	
	
	
	
	
	/*
	Arg = 20000;
	
	Threads = malloc(THREAD_NUMBER * sizeof(void*));
	
	printf("parent: creating threads\n");
	
	dwStart = Time_GetTick();
	for(i=0;i<THREAD_NUMBER;i++)
	{
		Threads[i] = Thread_Master_Open(ThreadFunction1, (void*)&Arg);
	}
	printf("parent: threads created in %d ms\n", Time_GetRelativeTick(Time_GetTick(), dwStart));
	
	printf("parent: sleeping for %d ms\n", SLEEP_TIME);
	Time_Sleep(SLEEP_TIME);
	
	printf("parent: send stop event to threads\n");
	for(i=0;i<THREAD_NUMBER;i++)
	{
		if(Threads[i])
			Thread_Master_SetCloseEvent(Threads[i]);
	}
	
	printf("parent: wait for thread termination\n");
	while(1)
	{
		n = 0;
		for(i=0;i<THREAD_NUMBER;i++)
		{
			if(Threads[i])
			{
				n++;
				if(Thread_Master_WaitThreadTermination(Threads[i], 0, 0))
				{
					ExitCode = Thread_Master_Close(Threads[i]);
					Threads[i] = NULL;
					printf("parent: exit code: %d\n", ExitCode);
				}
			}
		}
		
		if(!n)
			break;
	}
	printf("done\n");
	*/
	
	return 0;
}

