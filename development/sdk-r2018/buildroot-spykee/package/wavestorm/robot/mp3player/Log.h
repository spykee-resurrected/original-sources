#ifndef _INC_LOG_H_
#define _INC_LOG_H_

#include <stdio.h>
#include <stdarg.h>

#include <Types.h>

/* comment to compile with debugging info */
//#define DEBUG_LOG

/*
	macros:
	LOG is always defined
	LOG_DEBUG is used only in debugging compilation
*/
#define LOG(Log,...)	Log_DoLog(Log, __FILE__, __LINE__, (char*)__FUNCTION__, __VA_ARGS__)
#define LOG_DEBUG(...)	LOG(NULL, __VA_ARGS__)

#ifndef LOG_TRACE
#ifdef __cplusplus
#define LOG_TRACE()			LOG_DEBUG("TRACE: %s()\n", __PRETTY_FUNCTION__)
#else
#define LOG_TRACE()			LOG_DEBUG("TRACE: %s()\n", __FUNCTION__)
#endif
#endif


typedef struct
{
	uint32	Mode;
	
	// file data
	char *	Filename;
	FILE *	File;
	int		FD;
	
	// presentation options
	int		Padding;
	
}TLog;


// flags for Log_SetMode
#define LOG_NONE		0x00000000
#define LOG_AUTO_FLUSH	0x00000001		// flush each line
#define LOG_SERIALIZE	0x00000002		// not implemented on linux
#define LOG_WRITE_LINE	0x00000004		// append '\n' at end

#define LOG_SHOW_DATE		0x00000100	// show precise date
#define LOG_SHOW_PID		0x00000200	// show pid, not really usefull
#define LOG_SHOW_FILE		0x00000400
#define LOG_SHOW_LINE		0x00000800
#define LOG_SHOW_FUNCTION	0x00001000


void	Log_SetDefault(TLog *Log);

void	Log_Reset(TLog *Log);
void	Log_SetMode(TLog *Log, uint32 Mode);
int		Log_SetFile(TLog *Log, FILE *File);
int		Log_SetFD(TLog *Log, int FD);

int		Log_DoLog(TLog *Log, char *Filename, int Line, char *Function, const char *Format, ...) __attribute__ ((format(printf, 5, 6)));

#endif
