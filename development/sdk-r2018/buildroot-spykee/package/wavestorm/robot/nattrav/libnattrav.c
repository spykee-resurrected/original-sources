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

#include <Types.h>
#include <NatTravClient.h>
#include <Log.h>
#include <Strings.h>

#define _LIB_NATTRAV_SOURCE_
#include <libnattrav.h>

#ifdef WIN32
#define DLL_EXPORT	__declspec(dllexport)
#else
#define DLL_EXPORT
#endif


DLL_EXPORT char* Nattrav_ErrorString(int ErrorID)
{
	switch(ErrorID)
	{
		case NATTRAV_ERRORID_NONE:
			return "NONE";
		case NATTRAV_ERRORID_INVALID_CREDENTIALS:
			return "INVALID_CREDENTIALS";
		case NATTRAV_ERRORID_RECIPIENT_NOT_FOUND:
			return "RECIPIENT_NOT_FOUND";
		case NATTRAV_ERRORID_RECIPIENT_NOT_AVAILABLE:
			return "RECIPIENT_NOT_AVAILABLE";
		case NATTRAV_ERRORID_CONNECTION_WITH_CB:
			return "CONNECTION_WITH_CB";
		case NATTRAV_ERRORID_FAILED:
			return "TRAVERSAL_FAILED";
		default:
			return "INTERNAL (default)";
	}
}


DLL_EXPORT int Nattrav_Init(char *LogFile)
{
	TLog Log;
	
	if(!LogFile)
		return 0;

	memset(&Log, 0, sizeof(TLog));
	Log.File = fopen(LogFile, "w");
	if(!Log.File)
		Log.File = stdout;

	Log.Mode = 0;
	Log.Mode |= LOG_AUTO_FLUSH;
	Log.Mode |= LOG_SHOW_FILE;
	Log.Mode |= LOG_SHOW_LINE;
	Log.Mode |= LOG_SHOW_FUNCTION;
	Log.Mode |= LOG_SHOW_DATE;
	//Log.Mode |= LOG_SHOW_PID;
	Log.Filename = NULL;
	Log.FD = -1;
	Log.Padding = 70;
	//Log.File = stdout;
	Log_SetDefault(&Log);
	
	LOG_TRACE();
	LOG_DEBUG("nattrav library, compiled at %s\n", __DATE__);
	
	return 1;
}


DLL_EXPORT void * Nattrav_Open(void)
{
	LOG_TRACE();

	return (void*)NatTravClient_Open();
}


DLL_EXPORT int Nattrav_SetParameter(void *Handle, char *Name, char *Value)
{
	int ErrorID = 0, Result;
	char ValueEx[256];


	LOG_TRACE();
	
	LOG_DEBUG("NatTravClient_SetParameter(%s,%s)\n", Name, Value);
	
	if(!Handle || !Name || !Value)
	{
		LOG_DEBUG("nattrav: error: invalid arguments (%p,%s,%s)\n", Handle, Name, Value);
		return 0;
	}
	
	if(strcmp(Name, "server") == 0)
	{
		Name = "servername";
	}
	else if(strcmp(Name, "type") == 0)
	{
		if(strcmp(Value, "recipient") == 0)
			Value = "target";
	}
	else if(strcmp(Name, "recipient-login") == 0)
	{
		Name = "targetlogin";
	}
	else if(strcmp(Name, "recipient-password") == 0)
	{
		Name = "targetpassword";
	}
	else if(strcmp(Name, "server-tcp-ports") == 0)
	{
		Name = "tcpport";
	}
	else if(strcmp(Name, "server-udp-ports") == 0)
	{
		Name = "udpport";
	}
	else if(strcmp(Name, "port-forwarding") == 0)
	{
		int i, lValue;
		
		//ValueEx
		lValue = strlen(Value);
		for(i=0;i<lValue;i++)
		{
			if(Value[i] == ',')
				break;
		}
		if(i >= lValue)
		{
			// comma not found, so we duplicate port
			snprintf(ValueEx, sizeof(ValueEx) - 1, "%s,%s", Value, Value);
			Value = ValueEx;
		}
		
		Name = "portforwarding";
		
	}
	else if(strcmp(Name, "domain") == 0 || strcmp(Name, "service") == 0)
	{
		// keep name
	}
	else
	{
		LOG_DEBUG("nattrav: error: invalid parameter: %s\n", Name);
		return NATTRAV_ERRORID_INTERNAL;
	}
	
	Result = NatTravClient_SetParameter(Handle, Name, Value, &ErrorID);
	if(!Result)
		LOG_DEBUG("nattrav: error: NatTravClient_SetParameter(%s,%s): %d\n", Name, Value, ErrorID);

	return Result;
}


DLL_EXPORT int Nattrav_Connect(void *Handle, int *pErrorID, int *pSocket)
{
	int ErrorID = 0, Result, Socket = -1;


	if(!Handle || !pErrorID || !pSocket)
	{
		LOG_DEBUG("nattrav: error: invalid arguments\n");
		if(pErrorID)
			*pErrorID = NATTRAV_ERRORID_INTERNAL;
		return 0;
	}

	Result = NatTravClient_Loop(Handle, &ErrorID, &Socket);
	if(!Result)
	{
		LOG_DEBUG("nattrav: error: NatTravClient_Connect(): %d\n", ErrorID);

		// translate error message
		switch(ErrorID)
		{
			case ERROR_NONE:
				*pErrorID = NATTRAV_ERRORID_NONE;
				break;
			case ERROR_INVALID_CREDENTIALS:
				*pErrorID = NATTRAV_ERRORID_INVALID_CREDENTIALS;
				break;
			case ERROR_TARGET_NOT_AVAILABLE:
				*pErrorID = NATTRAV_ERRORID_RECIPIENT_NOT_AVAILABLE;
				break;
			case ERROR_TARGET_NOT_FOUND:
				*pErrorID = NATTRAV_ERRORID_RECIPIENT_NOT_FOUND;
				break;
			case ERROR_TIMEOUT_CB:
			case ERROR_CANNOT_CONNECT:
				*pErrorID = NATTRAV_ERRORID_CONNECTION_WITH_CB;
				break;
			case ERROR_PORT_FWD:
			case ERROR_TRAVERSAL:
			case ERROR_FAILURE:
				*pErrorID = NATTRAV_ERRORID_FAILED;
				break;
			default:
				*pErrorID = NATTRAV_ERRORID_INTERNAL;
				break;
		}
	}
	else
	{
		if(Socket != -1)
		{
			LOG_DEBUG("nattrav: connection successful\n");
			*pSocket = Socket;
		}
	}
	return Result;
}


DLL_EXPORT int Nattrav_Close(void *Handle)
{
	LOG_TRACE();

	if(!Handle)
		return 1;

	return NatTravClient_Close(Handle);
}


DLL_EXPORT void Nattrav_Cleanup(void)
{
	LOG_TRACE();
	// nothing to do
}
