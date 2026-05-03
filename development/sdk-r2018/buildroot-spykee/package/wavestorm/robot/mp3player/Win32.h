#ifndef _INC_WIN32_H_
#define _INC_WIN32_H_

#ifdef LINUX

// some functions very useful coming from win32 api
#include <unistd.h>

unsigned int GetTickCount(void);

#define Sleep(u)	usleep((u) * 1000)

#endif

#endif
