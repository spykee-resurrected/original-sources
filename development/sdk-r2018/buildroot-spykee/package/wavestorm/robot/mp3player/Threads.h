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

#endif
