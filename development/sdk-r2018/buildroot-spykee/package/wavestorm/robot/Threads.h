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

#ifndef _INC_THREADS_H_
#define _INC_THREADS_H_

#include <Types.h>

/*
	wrapper for win32 like thread functions
	include pthread.h before
*/

typedef pthread_mutex_t CRITICAL_SECTION,*PCRITICAL_SECTION,*LPCRITICAL_SECTION;
typedef void* (*LPTHREAD_START_ROUTINE)(void *lpParameter);

#define InitializeCriticalSection(lpCriticalSection)	pthread_mutex_init(lpCriticalSection, NULL)
#define DeleteCriticalSection(lpCriticalSection)		pthread_mutex_destroy(lpCriticalSection)

#define EnterCriticalSection(lpCriticalSection)			pthread_mutex_lock(lpCriticalSection)
#define LeaveCriticalSection(lpCriticalSection)			pthread_mutex_unlock(lpCriticalSection)

#define GetCurrentThreadId()							pthread_self()

/*
	Functions to use for master/slave threads
*/

typedef int (*SlaveThreadProc)(void *pThread, void *Data);

typedef struct
{
	CRITICAL_SECTION CS;
//	HANDLE	hThread;
	int		IsRunning;
	int		DoStop;
	
	SlaveThreadProc Proc;
	void *	Data;
	
	int		ExitCode;
	
}TThread;

int		Thread_Slave_GetCloseEvent(void *hThread);

void *	Thread_Master_Open(SlaveThreadProc Proc, void *Data);
void	Thread_Master_SetCloseEvent(void *hThread);
int		Thread_Master_WaitThreadTermination(void *hThread, int Timeout, int Block);
int		Thread_Master_Close(void *hThread);

/*
//void	Threads_InitializeCriticalSection(LPCRITICAL_SECTION lpCriticalSection);
//void	Threads_DeleteCriticalSection(LPCRITICAL_SECTION lpCriticalSection);
//void	Threads_EnterCriticalSection(LPCRITICAL_SECTION lpCriticalSection);
//void	Threads_LeaveCriticalSection(LPCRITICAL_SECTION lpCriticalSection);
int		Threads_Create(LPTHREAD_START_ROUTINE lpStartAddr, void *lpvThreadParam);
//DWORD	Threads_GetCurrentThreadId(void);
*/

#endif
