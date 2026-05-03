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

#ifdef WIN32
#include <windows.h>
#include <winsock2.h>
#endif

#include <SSL.h>
#include <NetHelpers.h>
#include <Strings.h>
#include <CliParser.h>
#include <Log.h>
#include <TimeTools.h>

static char TmpIPBuf[20];
#define INT_TO_IP(ip)	(Net_DwordToIP(ip, TmpIPBuf))


int Cmd_Client(int nArgs, char **Args)
{
	char *Server = NULL;
	char *CertFile = NULL;
	char *PrivateKeyFile = NULL;
	char *CACertFile = NULL;
	char *Ciphers = NULL;
	int ConnectTimeout = 5;
	TParser_Arg ArgParser[] = {
		{"-s",	"--server", "server address", "fqdn|ip:port", &Server, ARG_TYPE_STRING, 1},
		{NULL,	"--certificate", "certificate file", "cert.pem", &CertFile, ARG_TYPE_STRING, 0},
		{NULL,	"--key", "private key file", "key.pem", &PrivateKeyFile, ARG_TYPE_STRING, 0},
		{NULL,	"--ca-certificate", "CA certificate file", "ca-cert.pem", &CACertFile, ARG_TYPE_STRING, 0},
		{NULL,	"--ciphers", "cipher list", "AES256-SHA ADH-AES256-SHA", &Ciphers, ARG_TYPE_STRING, 0},
		{NULL,	"--connect-timeout", "connect timeout", "5", &ConnectTimeout, ARG_TYPE_INT, 0},
		{NULL,	NULL,	NULL, NULL, 0, 0}
	};
	int n, Socket = -1, Result, lLine, szRead, szWrite;
	char **Array, Line[512];
	DWORD dwIP, dwStart, dwDelay;
	WORD wPort;
	TSSLClient *SSLClient = NULL;
	
	
	if(!Parser_GrabArgs(ArgParser, nArgs, Args))
		return 0;
	
	{
		TLog Log;
		
		Log.Mode = 0;
		Log.Mode |= LOG_AUTO_FLUSH;
		Log.Mode |= LOG_SHOW_DATE;
		Log.Mode |= LOG_SHOW_LINE;
		Log.Mode |= LOG_SHOW_FILE;
		Log.Filename = NULL;
		Log.FD = -1;
		Log.File = stdout;
		Log_SetDefault(&Log);
	}
	
	Net_Init();
	SSL_Init();
	
	n = 0;
	Array = String_Split(Server, ':', &n);
	if(!Array)
	{
		LOG_DEBUG("error: String_Split()\n");
		goto _end_;
	}
	
	if(n != 2)
	{
		LOG_DEBUG("error: invalid server format\n");
		goto _end_;
	}
	
	if(!Net_GetHostIP(Array[0], &dwIP))
	{
		LOG_DEBUG("error: Net_GetHostIP()\n");
		goto _end_;
	}
	
	wPort = htons(atoi(Array[1]));
	if(!wPort)
	{
		LOG_DEBUG("error: invalid server port\n");
		goto _end_;
	}
	
	SSLClient = SSL_Client_Open(CertFile, PrivateKeyFile, CACertFile, Ciphers);
	if(!SSLClient)
	{
		LOG_DEBUG("error: SSL_Client_Open()\n");
		goto _end_;
	}
	
	Socket = Net_OpenTCPSocket();
	if(Socket < 0)
	{
		LOG_DEBUG("error: Net_OpenTCPSocket()\n");
		goto _end_;
	}
	
	LOG_DEBUG("connecting to %s:%d\n", INT_TO_IP(dwIP), ntohs(wPort));
	
	if(!Net_ConnectNonBlock(Socket, dwIP, wPort))
	{
		LOG_DEBUG("error: Net_ConnectNonBlock()\n");
		goto _end_;
	}
	
	// socket connect loop
	dwStart = Time_GetTick();
	while(1)
	{
		Result = Net_CheckNonBlockConnect(Socket);
		if(Result == -1)
		{
			LOG_DEBUG("error: Net_CheckNonBlockConnect()\n");
			goto _end_;
		}
		
		if(Result > 0)
			break;
		
		dwDelay = Time_GetRelativeTick(Time_GetTick(), dwStart);
		if(dwDelay >= ConnectTimeout * 1000)
		{
			LOG_DEBUG("connection timeout\n");
			goto _end_;
		}
		
		Time_Sleep(100);
	}
	
	LOG_DEBUG("connected to %s:%d\n", INT_TO_IP(dwIP), ntohs(wPort));
	
	if(!SSL_Client_SetFD(SSLClient, Socket))
	{
		LOG_DEBUG("error: SSL_Client_SetFD()\n");
		goto _end_;
	}
	
	// ssl connect loop
	dwStart = Time_GetTick();
	while(1)
	{
		Result = SSL_Client_Connect(SSLClient);
		
		if(Result < 0)
		{
			LOG_DEBUG("error: SSL_Client_Connect()\n");
			goto _end_;
		}
		
		if(Result > 0)
			break;
		
		dwDelay = Time_GetRelativeTick(Time_GetTick(), dwStart);
		if(dwDelay >= ConnectTimeout * 1000)
		{
			LOG_DEBUG("ssl connection timeout\n");
			goto _end_;
		}
		
		Time_Sleep(100);
	}
	
	// client main loop
	while(1)
	{
		Line[0] = 0;
		fgets(Line, sizeof(Line) - 1, stdin);
		lLine = String_Trim(Line, 0);
		
		if(lLine <= 0)
			continue;
		
		if(strcmp(Line, "exit") == 0)
			break;
		
		printf("send [%s]\n", Line);
		szWrite = SSL_write(SSLClient->SSL_Session, Line, lLine + 1);
		if(szWrite <= 0)
		{
			LOG_DEBUG("error: SSL_write()\n");
			break;
		}
		
		if(szWrite != lLine + 1)
		{
			LOG_DEBUG("error: write truncated (%d/%d)\n", szWrite, lLine + 1);
			break;
		}
		
		// read reply
		szRead = SSL_read(SSLClient->SSL_Session, Line, sizeof(Line));
		if(szRead <= 0)
		{
			LOG_DEBUG("error: SSL_read()\n");
			break;
		}
		
		LOG_DEBUG("[%.*s]\n", szRead, Line);
	}
	
_end_:
	if(SSLClient)
		SSL_Client_Close(SSLClient);
	
	Net_CloseSocket(&Socket);
	
	if(Array)
		String_DestroySplitArray(Array);
	
	Net_Cleanup();
	
	return 0;
}


static int Net_TryAccept(int ListenSocket, int *pSocket, DWORD *pdwIP, WORD *pwPort)
{
	fd_set ReadFD;
	struct timeval TV;
	int MaxFD, Result;
	
	
	MaxFD = 0;
	
	// wait for incoming packet
	FD_ZERO(&ReadFD);
	
	// add local socket
	FD_SET(ListenSocket, &ReadFD);
	MaxFD = (ListenSocket > MaxFD) ? ListenSocket : MaxFD;
	
	TV.tv_sec = 0;
	TV.tv_usec = 0;
	
	Result = select(MaxFD + 1, &ReadFD, NULL, NULL, &TV);
	if(Result == 0)
		return 0;
	
	if(Result < 0)
	{
		if(Net_GetLastError())
		{
			LOG_DEBUG("error: select()\n");
			return -1;
		}
		return 0;
	}
	
	if(ListenSocket >= 0 && FD_ISSET(ListenSocket, &ReadFD))
	{
		int Socket = -1;
		
		if(!Net_Accept(ListenSocket, &Socket, pdwIP, pwPort))
		{
			LOG_DEBUG("error: Net_Accept()\n");
			return 0;
		}
		
		*pSocket = Socket;
		
		return 1;
	}
	
	return 0;
}


int Cmd_Server(int nArgs, char **Args)
{
	int Port = 0;
	char *CertFile = NULL;
	char *PrivateKeyFile = NULL;
	char *CACertFile = NULL;
	char *DHFile = NULL;
	char *Ciphers = "ALL NULL";
	int AcceptTimeout = 5;
	TParser_Arg ArgParser[] = {
		{"-p",	"--port", "server port", "999", &Port, ARG_TYPE_INT, 1},
		{NULL,	"--certificate", "certificate file", "cert.pem", &CertFile, ARG_TYPE_STRING, 0},
		{NULL,	"--key", "private key file", "key.pem", &PrivateKeyFile, ARG_TYPE_STRING, 0},
		{NULL,	"--ca-certificate", "CA certificate file", "ca-cert.pem", &CACertFile, ARG_TYPE_STRING, 0},
		{NULL,	"--dh-param", "DH parameters", "dh1024.pem", &DHFile, ARG_TYPE_STRING, 0},
		{NULL,	"--ciphers", "cipher list", "AES256-SHA ADH-AES256-SHA", &Ciphers, ARG_TYPE_STRING, 0},
		{NULL,	"--accept-timeout", "accept timeout (s.)", "5", &AcceptTimeout, ARG_TYPE_INT, 0},
		{NULL,	NULL,	NULL, NULL, 0, 0}
	};
	int Socket = -1, ListenSocket = -1, Result, szRead, szWrite;
	char Line[512];
	DWORD dwClientIP, dwStart, dwDelay;
	WORD wPort, wClientPort;
	TSSLServer *SSLServer = NULL;
	
	
	if(!Parser_GrabArgs(ArgParser, nArgs, Args))
		return 0;
	
	{
		TLog Log;
		
		Log.Mode = 0;
		Log.Mode |= LOG_AUTO_FLUSH;
		Log.Mode |= LOG_SHOW_DATE;
		Log.Mode |= LOG_SHOW_LINE;
		Log.Mode |= LOG_SHOW_FILE;
		Log.Filename = NULL;
		Log.FD = -1;
		Log.File = stdout;
		Log_SetDefault(&Log);
	}
	
	Net_Init();
	SSL_Init();
	
	wPort = htons(Port);
	if(!wPort)
		goto _end_;
	
	SSLServer = SSL_Server_Open(CertFile, PrivateKeyFile, CACertFile, DHFile, Ciphers);
	if(!SSLServer)
	{
		LOG_DEBUG("error: SSL_Server_Open()\n");
		goto _end_;
	}
	
	LOG_DEBUG("opening listen socket on port %d\n", ntohs(wPort));
	
	ListenSocket = Net_OpenTCPSocket();
	if(ListenSocket < 0)
	{
		LOG_DEBUG("error: Net_OpenTCPSocket()\n");
		goto _end_;
	}
	
	if(!Net_BindSocket(ListenSocket, htonl(INADDR_ANY), wPort))
	{
		LOG_DEBUG("error: Net_BindSocket()\n");
		goto _end_;
	}
	
	if(!Net_Listen(ListenSocket, 0))
	{
		LOG_DEBUG("error: Net_Listen()\n");
		goto _end_;
	}
	
_again_:
	// socket accpet loop
	while(1)
	{
		Result = Net_TryAccept(ListenSocket, &Socket, &dwClientIP, &wClientPort);
		
		if(Result < 0)
		{
			LOG_DEBUG("error: Net_TryAccept()\n");
			goto _end_;
		}
		
		if(Result > 0)
			break;
		
		Time_Sleep(10);
	}
	
	LOG_DEBUG("client connectd: %s:%d\n", INT_TO_IP(dwClientIP), ntohs(wClientPort));
	
	// ssl accept loop
	if(!SSL_Server_SetFD(SSLServer, Socket))
	{
		LOG_DEBUG("error: SSL_Server_SetFD()\n");
		goto _end_;
	}
	
	// ssl accept loop
	dwStart = Time_GetTick();
	while(1)
	{
		Result = SSL_Server_Accept(SSLServer);
		if(Result < 0)
		{
			LOG_DEBUG("error: SSL_Server_Accept()\n");
			goto _end_retry_;
		}
		
		if(Result > 0)
			break;
		
		dwDelay = Time_GetRelativeTick(Time_GetTick(), dwStart);
		if(dwDelay >= AcceptTimeout * 1000)
		{
			LOG_DEBUG("ssl connection timeout\n");
			goto _end_retry_;
		}
		
		Time_Sleep(100);
	}
	
	// main loop
	while(1)
	{
		szRead = SSL_read(SSLServer->SSL_Session, Line, sizeof(Line));
		if(szRead <= 0)
		{
			LOG_DEBUG("error: SSL_read()\n");
			break;
		}
		
		printf("received [%.*s]\n", szRead, Line);
		
		szWrite = SSL_write(SSLServer->SSL_Session, Line, szRead);
		if(szWrite <= 0)
		{
			LOG_DEBUG("error: SSL_write()\n");
			break;
		}
		
		if(szWrite != szRead)
		{
			LOG_DEBUG("error: write truncated (%d/%d bytes)\n", szWrite, szRead);
			break;
		}
	}
_end_retry_:
	LOG_DEBUG("client disconnected\n");
	
	SSL_Server_CloseSession(SSLServer);
	Net_CloseSocket(&Socket);
	goto _again_;
	
_end_:
	if(SSLServer)
		SSL_Server_Close(SSLServer);
	
	Net_CloseSocket(&Socket);
	Net_CloseSocket(&ListenSocket);
	
	Net_Cleanup();
	
	return 0;
}


int main(int nArgs, char **Args)
{
	TParser_Command Commands[] = {
		{"client", Cmd_Client},
		{"server", Cmd_Server},
		
		{NULL, NULL}
	};
	
	return Parser_Exec(nArgs, Args, Commands);
}
