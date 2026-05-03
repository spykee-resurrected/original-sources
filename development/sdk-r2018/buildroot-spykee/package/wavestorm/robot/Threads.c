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
#include <errno.h>

#include <Threads.h>
#include <TimeTools.h>
#include <Log.h>


#define LOCK(u)		EnterCriticalSection(u)
#define UNLOCK(u)	LeaveCriticalSection(u)



#ifdef LINUX
// CPU stack size
#define STACK_SIZE	  32768	//	OPTIMIZE_SCALABILITY
//#define STACK_SIZE	  65536

int CreateThreadLinux(LPTHREAD_START_ROUTINE lpStartAddr, void *lpvThreadParam)
{
	pthread_attr_t pth_attr;
	pthread_t thread;
	
	
	pthread_attr_init(&pth_attr);
	pthread_attr_setdetachstate(&pth_attr, PTHREAD_CREATE_DETACHED);
	pthread_attr_setstacksize(&pth_attr, STACK_SIZE);
	
	
#ifdef HAVE_PTHREAD_SIGMASK
	sigset_t newmask, oldmask;
	
	//	The idea is that only the main thread handles all the signals with posix threads.
	//	Signals are blocked for any other thread.
	
	sigemptyset(&newmask);
	sigaddset(&newmask, SIGCHLD);
	sigaddset(&newmask, SIGTERM);
	sigaddset(&newmask, SIGQUIT);
	sigaddset(&newmask, SIGINT);
	sigaddset(&newmask, SIGHUP);
	pthread_sigmask(SIG_BLOCK, &newmask, &oldmask);	//	block signals
#endif
	
	if(pthread_create(&thread, &pth_attr, lpStartAddr, lpvThreadParam))
	{
#ifdef HAVE_PTHREAD_SIGMASK
		pthread_sigmask(SIG_SETMASK, &oldmask, NULL);	// restore the mask
#endif /* HAVE_PTHREAD_SIGMASK */
		return 0;
	}
	
#ifdef HAVE_PTHREAD_SIGMASK
	pthread_sigmask(SIG_SETMASK, &oldmask, NULL);	// restore the mask
#endif /* HAVE_PTHREAD_SIGMASK */
	
	pthread_attr_destroy(&pth_attr);
	
	return 1;
}
#endif


static void * InternalThreadLinuxProc(void *lpParameter)
{
	TThread *pThread = (TThread*)lpParameter;
	int ExitCode;
	
	pThread->IsRunning = 1;
	
	// suspend
	LOCK(&pThread->CS);
	UNLOCK(&pThread->CS);
	
	ExitCode = pThread->Proc(pThread, pThread->Data);
	
	pThread->ExitCode = ExitCode;
	pThread->IsRunning = 0;
	
	return NULL;
}


void * Thread_Master_Open(SlaveThreadProc Proc, void *Data)
{
	TThread *pThread;
//	HANDLE hThread;
	int Result;
	
	
	if(!Proc)
		return NULL;
	
	pThread = malloc(sizeof(TThread));
	memset(pThread, 0, sizeof(TThread));
	
	InitializeCriticalSection(&pThread->CS);
	
	pThread->Proc = Proc;
	pThread->Data = Data;
	
	// lock before calling new thread, so child thread is suspended
	LOCK(&pThread->CS);
	
	//hThread = CreateThread(NULL, 0, InternalThreadProc, (void*)pThread, 0, NULL);
	Result = CreateThreadLinux(InternalThreadLinuxProc, (void*)pThread);
	
	/*
	hThread = CreateThread(NULL, 0, InternalThreadProc, (void*)pThread, CREATE_SUSPENDED, NULL);
	*/
	if(!Result)
	{
		// we garanty that all resources are freed if we return NULL
		LOG_DEBUG("error: CreateThread(): %lu\n", errno);
		UNLOCK(&pThread->CS);
		DeleteCriticalSection(&pThread->CS);
		free(pThread);
		return NULL;
	}
	
	pThread->IsRunning = 1;
	
#if 0
	//pThread->hThread = hThread;
	
	
	//ResumeThread(hThread);
	
	// wait that thread is in running state
	while(!pThread->IsRunning)
		Time_Sleep(1);
#endif
	
	// release thread
	UNLOCK(&pThread->CS);
	
	// thread is running
	
	return (void*)pThread;
}


void Thread_Master_SetCloseEvent(void *hThread)
{
	TThread *pThread = (TThread*)hThread;
	
	if(!hThread)
		return;
	
	pThread->DoStop = 1;
}


int Thread_Slave_GetCloseEvent(void *hThread)
{
	TThread *pThread = (TThread*)hThread;
	
	if(!hThread)
		return 0;
	
	return (pThread->DoStop != 0);
}


int Thread_Master_WaitThreadTermination(void *hThread, int Timeout, int Block)
{
	TThread *pThread = (TThread*)hThread;
	
	
	// fixme: may cause an infinite loop if Block = 0
	if(!hThread)
	{
		LOG_DEBUG("threads: invalid null handle\n");
		return 0;
	}
	
	if(Block)
	{
		while(pThread->IsRunning)
			Time_Sleep(Timeout);
		
		return 1;
	}
	else
	{
		if(pThread->IsRunning)
			return 0;
		return 1;
	}
}


int Thread_Master_Close(void *hThread)
{
	TThread *pThread = (TThread*)hThread;
	DWORD ExitCode = 0;
	
	
	if(!hThread)
		return 0;
	
	DeleteCriticalSection(&pThread->CS);
	//CloseHandle(pThread->hThread);
	ExitCode = pThread->ExitCode;
	free(pThread);
	
	return ExitCode;
}
