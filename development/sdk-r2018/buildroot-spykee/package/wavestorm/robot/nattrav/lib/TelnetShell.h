#ifndef _INC_TELNET_SHELL_
#define _INC_TELNET_SHELL_

#include <CliParser.h>

#define BUFFER_SIZE		1024

typedef struct
{
	int		Socket;
	uint32	dwIP;
	uint16	wPort;
	
	char	BufferIn[BUFFER_SIZE];
	int		lBufferIn;
	
	char	BufferOut[BUFFER_SIZE];
	
	int		CmdID;	// current command ID in process
	
}TClient;

void	TelnetShell_Init(void);

int		TelnetShell_Open(int Port);
void	TelnetShell_Close(void);

void	TelnetShell_RegisterCmd(char *Cmd, int (*Function)(TClient *pClient, int nArgs, char **Args));

int		TelnetShell_Process(void);

int		TelnetShell_GetArgs(TClient *pClient, TParser_Arg *ArgParser, int nArgs, char **Args);
int		TelnetShell_WriteLine(TClient *pClient, char *Buffer, int lBuffer);

#endif
