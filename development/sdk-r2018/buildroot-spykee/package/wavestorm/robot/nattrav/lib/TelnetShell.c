#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include <Telnet.h>
#include <Strings.h>
#include <NetHelpers.h>
#include <TelnetShell.h>
#include <TimeTools.h>
#include <Log.h>

#define LISTEN_PORT		23
#define MAX_CLIENTS		8
#define COMMAND_POLL_DELAY	800

typedef struct
{
	char *Name;
	int (*Function)(TClient *pClient, int nArgs, char **Args);
}TCommand;

TClient Clients[MAX_CLIENTS];
int ListenSocket = -1;
TCommand *Commands = NULL;
int nCommands = 0;
uint32 dwLastCommandCheckTick = 0;

#define WELCOME	"telnet shell v1.0"

#define MAX(u,v)	((u)>(v)?(u):(v))



static void Client_Close(TClient *pClient)
{
	Net_CloseSocket(&pClient->Socket);
	pClient->dwIP = 0;
	pClient->wPort = 0;
	pClient->CmdID = -1;
}


static int Client_GetFreeID()
{
	TClient *pClient;
	int i;
	
	
	for(i=0;i<MAX_CLIENTS;i++)
	{
		pClient = &Clients[i];
		
		if(pClient->Socket == -1)
			return i;
	}
	return -1;
}


void TelnetShell_RegisterCmd(char *Cmd, int (*Function)(TClient *pClient, int nArgs, char **Args))
{
	TCommand *pCommand;
	
	
	if(!Cmd || !Function)
		return;
	
	//printf("register command '%s', function %08x\n", Cmd, (unsigned int)Function);
	
	if(strcmp(Cmd, "help") == 0 || strcmp(Cmd, "?") == 0)
	{
		LOG_DEBUG("warning: can't override 'help' or '?' commands\n");
		return;
	}
	
	Commands = realloc(Commands, (nCommands + 1) * sizeof(TCommand));
	pCommand = &Commands[nCommands];
	nCommands++;
	
	pCommand->Name = strdup(Cmd);
	pCommand->Function = Function;
}


void TelnetShell_Init(void)
{
	TClient *pClient;
	int i;
	
	
	memset(Clients, 0, MAX_CLIENTS * sizeof(TClient));
	for(i=0;i<MAX_CLIENTS;i++)
	{
		pClient = &Clients[i];
		pClient->Socket = -1;
		pClient->CmdID = -1;
	}
	
	Parser_SetMode(PARSER_MODE_NODISPLAY);
}


void TelnetShell_Close(void)
{
	TClient *pClient;
	int i;
	
	for(i=0;i<MAX_CLIENTS;i++)
	{
		pClient = &Clients[i];
		Net_CloseSocket(&pClient->Socket);
	}
	
	if(Commands)
	{
		for(i=0;i<nCommands;i++)
		{
			if(Commands[i].Name)
				free(Commands[i].Name);
		}
		free(Commands);
	}
}


int TelnetShell_Open(int Port)
{
	int Socket;
	
	
	LOG_DEBUG("opening telnet shell server on port %d\n", Port);
	
	Socket = Net_OpenTCPSocket();
	if(Socket == -1)
		return 0;
	
	if(!Net_BindSocket(Socket, htonl(INADDR_LOOPBACK), htons(Port)))
	{
		Net_CloseSocket(&Socket);
		return 0;
	}
	
	if(!Net_Listen(Socket, 1))
	{
		Net_CloseSocket(&Socket);
		return 0;
	}
	
	ListenSocket = Socket;
	
	dwLastCommandCheckTick = Time_GetTick();
	
	return 1;
}


static int GetCommandID(char *Name)
{
	TCommand *pCommand;
	int i;
	
	for(i=0;i<nCommands;i++)
	{
		pCommand = &Commands[i];
		
		if(strcmp(pCommand->Name, Name) == 0)
			return i;
	}
	return -1;
}


static int Handle_Cmd(TClient *pClient, char *Line, int szLine)
{
	char **Array, *Token;
	int i, lArray, lToken;
	char **Args = NULL;
	int nArgs, nMaxArgs, Error;
	
	
	//printf("cmd: [%s]\n", Line);
	
	// build array command
	Array = String_Split(Line, ' ', &lArray);
	if(!Array)
		return 0;
	
	//printf("--- 0\n");
	
	Error = 0;
	nArgs = 0;
	nMaxArgs = 512;
	Args = malloc(nMaxArgs * sizeof(char*));
	memset(Args, 0, nMaxArgs * sizeof(char*));
	for(i=0;i<lArray;i++)
	{
		Token = Array[i];
		lToken = String_Trim(Token, 0);
		
		if(lToken > 0)
		{
			if(nArgs >= nMaxArgs)
			{
				LOG_DEBUG("warning: maximum arguments reached\n");
				Error = 1;
				break;
			}
			else
			{
				Args[nArgs] = strdup(Token);
				nArgs++;
			}
		}
	}
	//printf("--- 1\n");
	
	String_DestroySplitArray(Array);
	
	//printf("--- 2\n");
	
	//printf("nArgs: %d\n", nArgs);
	//for(i=0;i<nArgs;i++)
	//	printf("  -> %s\n", Args[i]);
	
	// exec command
	if(!Error && nArgs > 0)
	{
		TCommand *pCommand;
		char *Cmd;
		int n, ID;
		
		//printf("--- 3\n");
		
		Cmd = Args[0];
		
		// fixme: handle help command
		
		if(strcmp(Cmd, "help") == 0 || strcmp(Cmd, "?") == 0)
		{
			//printf("--- 4\n");
			
			if(nArgs > 1)
			{
				//printf("--- 5\n");
				
				// help about a command ?
				Cmd = Args[1];
				ID = GetCommandID(Cmd);
				if(ID >= 0)
				{
					// fixme: write this to socket
					pCommand = &Commands[ID];
					pClient->CmdID = ID;
					pCommand->Function(pClient, -1, NULL);
				}
				else
				{
					n = snprintf(pClient->BufferOut, BUFFER_SIZE - 1, "command '%s' not found\r\n", Cmd);
					send(pClient->Socket, pClient->BufferOut, n, 0);
				}
			}
			else
			{
				// generic help: show all commands
				n = 0;
				
				n += snprintf(pClient->BufferOut + n, BUFFER_SIZE - 1 - n, "list of commands\r\n");
				for(i=0;i<nCommands;i++)
				{
					pCommand = &Commands[i];
					n += snprintf(pClient->BufferOut + n, BUFFER_SIZE - 1 - n, "%s\r\n", pCommand->Name);
				}
				
				send(pClient->Socket, pClient->BufferOut, n, 0);
			}
		}
		else
		{
			//printf("--- 6\n");
			
			ID = GetCommandID(Cmd);
			if(ID >= 0)
			{
				//printf("--- 7\n");
				
				pCommand = &Commands[ID];
				pClient->CmdID = ID;
				pCommand->Function(pClient, nArgs - 1, Args + 1);
				
				// write DONE at the end of each non-help comand
				n = snprintf(pClient->BufferOut, BUFFER_SIZE - 1, "DONE\r\n");
				send(pClient->Socket, pClient->BufferOut, n, 0);
			}
			else
			{
				n = snprintf(pClient->BufferOut, BUFFER_SIZE - 1, "command '%s' not found\r\n", Cmd);
				send(pClient->Socket, pClient->BufferOut, n, 0);
			}
			
			//printf("--- 8\n");
		}
	}
	
	//printf("--- x\n");
	
	for(i=0;i<nArgs;i++)
	{
		if(Args[i])
			free(Args[i]);
	}
	free(Args);
	
	pClient->CmdID = -1;
	
	return !Error;
}


static int Handle_Msg(TClient *pClient)
{
	uint8 Byte;
	int i;
	char Cmd[BUFFER_SIZE];
	int lCmd;
	
	
	//printf("msg(%d): ", pClient->lBufferIn);
	//fflush(stdout);
	
	lCmd = 0;
	for(i=0;i<pClient->lBufferIn;i++)
	{
		Byte = pClient->BufferIn[i];
		
		switch(Byte)
		{
			case IAC:
			{
				uint8 Command, Option;
				
				// is there enough tailing data (2 at least) ?
				if(i + 2 > pClient->lBufferIn)
					goto _exit_;
				
				// we have at least 2 characters
				//printf("<IAC>");
				//fflush(stdout);
				
				Command = pClient->BufferIn[i + 1];
				//printf("\\%d", Command);
				//fflush(stdout);
				
				if(Command == xEOF)
				{
					//printf("\n");
					//printf("received xEOF\n");
					return 0;
				}
				
				// is there another character ?
				if(i + 2 < pClient->lBufferIn)
				{
					Option = pClient->BufferIn[i + 2];
					//printf("\\%d", Option);
					//fflush(stdout);
					
					i += 2;
				}
				else
				{
					i += 1;
				}
				
				break;
			}
			
			default:
			{
				if(isprint((char)Byte))
				{
					//printf("%c", (char)Byte);
					
					if(lCmd < sizeof(Cmd) - 1)
					{
						Cmd[lCmd] = Byte;
						lCmd++;
					}
					else
					{
						//printf("\ncommand too long\n");
					}
				}
				else
				{
					//printf("\\%d", Byte);
				}
				
				break;
			}
		}
	}
	//printf("\n");
	
_exit_:
	// update buffer
	memmove(pClient->BufferIn, pClient->BufferIn + i, pClient->lBufferIn - i);
	pClient->lBufferIn -= i;
	
	if(lCmd > 0)
	{
		Cmd[lCmd] = 0;
		lCmd = String_Trim(Cmd, lCmd);
		
		if(lCmd > 0)
		{
			if(lCmd == 4 && (strncmp(Cmd, "exit", 4) == 0 || strncmp(Cmd, "quit", 4) == 0))
				return 0;
			
			Handle_Cmd(pClient, Cmd, lCmd);
		}
	}
	
	return 1;
}


int TelnetShell_Process(void)
{
	fd_set ReadFD;
	int i, MaxFD, Result;
	struct timeval TV;
	TClient *pClient;
	uint32 dwNow;
	
	
	// keep low CPU usage
	dwNow = Time_GetTick();
	if(Time_GetRelativeTick(dwNow, dwLastCommandCheckTick) <= COMMAND_POLL_DELAY)
		return 0;
	
	dwLastCommandCheckTick = dwNow;
	
	MaxFD = 0;
	FD_ZERO(&ReadFD);
	
	// add listen socket
	FD_SET(ListenSocket, &ReadFD);
	MaxFD = MAX(MaxFD, ListenSocket);
	
	// add clients socket
	for(i=0;i<MAX_CLIENTS;i++)
	{
		pClient = &Clients[i];
		
		if(pClient->Socket != -1)
		{
			FD_SET(pClient->Socket, &ReadFD);
			MaxFD = MAX(MaxFD, pClient->Socket);
		}
	}
	
	TV.tv_sec = 0;
	TV.tv_usec = 0;
	
	Result = select(MaxFD + 1, &ReadFD, NULL, NULL, &TV);
	
	if(Result == -1)
	{
		LOG_DEBUG("error: select()\n");
		return -1;
	}
	
	// timeout
	if(Result == 0)
		return 0;
	
	// accept
	if(FD_ISSET(ListenSocket, &ReadFD))
	{
		int Socket;
		uint16 wPort;
		uint32 dwIP;
		
		
		if(!Net_Accept(ListenSocket, &Socket, &dwIP, &wPort))
		{
			LOG_DEBUG("error: accept()\n");
			//return 0;
		}
		else
		{
			int ID;
			
			ID = Client_GetFreeID();
			if(ID == -1)
			{
				LOG_DEBUG("maximum clients reached\n");
				Net_CloseSocket(&Socket);
			}
			else
			{
				int n;
				char TmpBuf[20];
				
				LOG_DEBUG("accepted new client %s:%d at index %d\n", Net_DwordToIP(dwIP, TmpBuf), ntohs(wPort), ID);
				
				// new client
				pClient = &Clients[ID];
				pClient->dwIP = dwIP;
				pClient->wPort = wPort;
				pClient->Socket = Socket;
				pClient->CmdID = -1;
				pClient->lBufferIn = 0;
				
				// send welcome string
				n = snprintf(pClient->BufferOut, BUFFER_SIZE - 1, "%s\r\n", WELCOME);
				send(pClient->Socket, pClient->BufferOut, n, 0);
			}
		}
	}
	
	// read
	for(i=0;i<MAX_CLIENTS;i++)
	{
		pClient = &Clients[i];
		
		if(pClient->Socket != -1 && FD_ISSET(pClient->Socket, &ReadFD))
		{
			int szRead, szBuf;
			char *pBuf;
			
			//printf("message from client %d\n", i);
			
			pBuf = pClient->BufferIn + pClient->lBufferIn;
			szBuf = BUFFER_SIZE - pClient->lBufferIn;
			
			szRead = recv(pClient->Socket, pBuf, szBuf, 0);
			if(szRead == -1)
			{
				LOG_DEBUG("error: recv()\n");
				Client_Close(pClient);
				continue;
			}
			
			if(szRead == 0)
			{
				LOG_DEBUG("connection id %d closed\n", i);
				Client_Close(pClient);
				continue;
			}
			
			pClient->lBufferIn += szRead;
			
			if(!Handle_Msg(pClient))
			{
				LOG_DEBUG("connection id %d closed\n", i);
				Client_Close(pClient);
				continue;
			}
		}
	}
	
	return 0;
}


int TelnetShell_GetArgs(TClient *pClient, TParser_Arg *ArgParser, int nArgs, char **Args)
{
	if(nArgs < 0 && pClient->CmdID >= 0)
	{
		// show help for this command
		char *Tag;
		int n;
		
		
		n = snprintf(pClient->BufferOut, BUFFER_SIZE - 1, "usage: %s ", Commands[pClient->CmdID].Name);
		
		while(ArgParser->ShortTag || ArgParser->LongTag)
		{
			Tag = ArgParser->ShortTag;
			if(!Tag)
				Tag = ArgParser->LongTag;
			
			if(!ArgParser->Required)
				n += snprintf(pClient->BufferOut + n, BUFFER_SIZE - 1 - n, "[");
			
			if(ArgParser->Type != ARG_TYPE_FLAG)
			{
				n += snprintf(pClient->BufferOut + n, BUFFER_SIZE - 1 - n, "%s %s", Tag, ArgParser->TypicalValue);
			}
			else
			{
				n += snprintf(pClient->BufferOut + n, BUFFER_SIZE - 1 - n, "%s", Tag);
			}
			
			if(!ArgParser->Required)
				n += snprintf(pClient->BufferOut + n, BUFFER_SIZE - 1 - n, "]");
			
			n += snprintf(pClient->BufferOut + n, BUFFER_SIZE - 1 - n, " ");
			
			ArgParser++;
		}
		
		if(n > 0)
		{
			// skip last space character
			n--;
			n += snprintf(pClient->BufferOut + n, BUFFER_SIZE - 1 - n, "\r\n");
			send(pClient->Socket, pClient->BufferOut, n, 0);
		}
		
		return 0;
	}
	else
	{
		if(!Parser_GrabArgs(ArgParser, nArgs, Args))
		{
			int n;
			n = snprintf(pClient->BufferOut, BUFFER_SIZE - 1, "syntax error\r\n");
			send(pClient->Socket, pClient->BufferOut, n, 0);
			return 0;
		}
	}
	return 1;
}


int TelnetShell_WriteLine(TClient *pClient, char *Buffer, int lBuffer)
{
	if(send(pClient->Socket, Buffer, lBuffer, 0) == -1)
		return 0;
	
	if(send(pClient->Socket, "\r\n", 2, 0) == -1)
		return 0;
	
	return 1;
}


#if 0

// sample code

int Cmd_Echo(TClient *pClient, int nArgs, char **Args)
{
	char *String;
	int Repeat = 1;
	TParser_Arg ArgParser[] = {
		{"-s",	"--string", "echo a string", "anything", &String, ARG_TYPE_STRING, 1},
		{"-r",	"--repeat", "repeat n time", "1", &Repeat, ARG_TYPE_INT, 0},
		{NULL,	NULL,	NULL, NULL, 0, 0}
	};
	int i, lString;
	
	
	if(!TelnetShell_GetArgs(pClient, ArgParser, nArgs, Args))
		return 0;
	
	if(Repeat < 0)
		Repeat = 0;
	
	lString = strlen(String);
	for(i=0;i<Repeat;i++)
	{
		if(!TelnetShell_WriteLine(pClient, String, lString))
			break;
	}
	
	return 1;
}

// commands : quit

int main(void)
{
	Net_Init();
	
	TelnetShell_Init();
	if(!TelnetShell_Open())
		return 0;
	
	//TelnetShell_RegisterCmd("echo", Cmd_Test);
	TelnetShell_RegisterCmd("echo", Cmd_Echo);
	
	while(1)
	{
		if(TelnetShell_Process() < 0)
			break;
		Sleep(100);
	}
	
	TelnetShell_Close();
	
	Net_Cleanup();
	
	return 0;
}

#endif
