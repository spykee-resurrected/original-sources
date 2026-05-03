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
#include <time.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>

#include <NetHelpers.h>
#include <Strings.h>
#include <CliParser.h>
#include <Log.h>
#include <Robot.h>
#include <Macros.h>
#include <Engine.h>
#include <TimeTools.h>


int Auto = 0;
int Background = 0;

int Activated = 0;
int DeactivateRequestTime = 0;
int BatteryLevel1000 = 1000;
int Charging = 0;
int SearchingBase = 0;
int LastBatteryUpdate = 0;

int BatteryDecreaseBy = 1;
int BatteryIncreaseBy = 3;


void SendMessageToRobot(int Socket, BYTE Type, DWORD Value)
{
	TEngineMsg Msg;
	char *StrMsg = NULL;
	
	if(Socket < 0)
		return;
	
	memset(&Msg, 0, sizeof(TEngineMsg));
	Msg.Type = Type;
	Msg.Value = Value;
	
	switch(Type)
	{
		case MESSAGE_TYPE_ACTIVATE:
			StrMsg = "ACTIVATE";
			break;
		case MESSAGE_TYPE_DEACTIVATE:
			StrMsg = "DEACTIVATE";
			break;
		case MESSAGE_TYPE_BATTERY_CHARGED:
			StrMsg = "BATTERY_CHARGED";
			break;
		case MESSAGE_TYPE_BATTERY_LEVEL:
			StrMsg = "BATTERY_LEVEL";
			break;
		case MESSAGE_TYPE_BASE_NOT_FOUND:
			StrMsg = "BASE_NOT_FOUND";
			break;
		case MESSAGE_TYPE_CHARGE_ON:
			StrMsg = "CHARGE_ON";
			break;
		case MESSAGE_TYPE_CHARGE_OFF:
			StrMsg = "CHARGE_OFF";
			break;
		default:
			StrMsg = "<UNK>";
			break;
	}
	
	LOG_DEBUG("sending message [%s][%d] [%d|%d]\n", StrMsg, Msg.Type, (Msg.Value >> 16) & 0x0000ffff, Msg.Value & 0x0000ffff);
	Net_SendTo(Socket, (BYTE*)&Msg, sizeof(TEngineMsg), htonl(INADDR_LOOPBACK), htons(ENGINE_WRITE_PORT));
}


int Loop(int Socket)
{
	int MaxFD, Result, szRead, StdInFD, Now;
	fd_set ReadFD;
	struct timeval TV;
	TEngineMsg Msg;
	
	
	if(Auto)
	{
		Now = time(NULL);
		
		// base search
		if(SearchingBase)
		{
			if(rand() % 100 < 5)
			{
				if(rand() % 100 < 60)
				{
					SendMessageToRobot(Socket, MESSAGE_TYPE_DEACTIVATE, 0);
					SendMessageToRobot(Socket, MESSAGE_TYPE_CHARGE_ON, 0);
					SearchingBase = 0;
					Charging = 1;
					DeactivateRequestTime = time(NULL);
				}
				else
				{
					SendMessageToRobot(Socket, MESSAGE_TYPE_BASE_NOT_FOUND, 0);
					SearchingBase = 0;
				}
			}
			// continue searching
		}
		
		// battery level
		if(!Charging)
		{
			if(Now - LastBatteryUpdate >= 10)
			{
				LastBatteryUpdate = Now;
				BatteryLevel1000 -= BatteryDecreaseBy;
				if(BatteryLevel1000 < 0)
					BatteryLevel1000 = 0;
				
				SendMessageToRobot(Socket, MESSAGE_TYPE_BATTERY_LEVEL, BatteryLevel1000 / 10);
			}
		}
		else
		{
			if(Now - LastBatteryUpdate >= 1)
			{
				LastBatteryUpdate = Now;
				BatteryLevel1000 += BatteryIncreaseBy;
				if(BatteryLevel1000 > 1000)
				{
					BatteryLevel1000 = 1000;
					SendMessageToRobot(Socket, MESSAGE_TYPE_BATTERY_CHARGED, 0);
					Charging = 0;
					
					SendMessageToRobot(Socket, MESSAGE_TYPE_BATTERY_LEVEL, BatteryLevel1000 / 10);
				}
				else
				{
					LOG_DEBUG("charging battery: %d.%d%%\n", BatteryLevel1000 / 10, BatteryLevel1000 % 10);
				}
			}
		}
		
		// deactivate timeout
		if(DeactivateRequestTime && time(NULL) - DeactivateRequestTime > 4)
		{
			LOG_DEBUG("warning: deactivate timeout\n");
			// fixme: kill robot process
			DeactivateRequestTime = 0;
			Activated = 0;
		}
	}
	
	
	StdInFD = fileno(stdin);
	
	MaxFD = 0;
	FD_ZERO(&ReadFD);
	
	// always add local tcp listen socket
	FD_SET(Socket, &ReadFD);
	MaxFD = MAX(Socket, MaxFD);
	
	if(!Background)
	{
		FD_SET(StdInFD, &ReadFD);
		MaxFD = MAX(StdInFD, MaxFD);
	}
	
	TV.tv_sec = 0;
	TV.tv_usec = 200*1000;
	
	Result = select(MaxFD + 1, &ReadFD, NULL, NULL, &TV);
	if(Result == 0)
		return 1;
	
	// error
	if(Result < 0)
		return 0;
	
	// handle read from connection socket
	if(Socket >= 0 && FD_ISSET(Socket, &ReadFD))
	{
		szRead = Net_RecvFrom(Socket, (BYTE*)&Msg, sizeof(TEngineMsg), NULL, NULL);
		if(szRead < 0)
		{
			LOG_DEBUG("error: recvfrom()\n");
			return 0;
		}
		if(szRead != sizeof(TEngineMsg))
			LOG_DEBUG("warning: truncated read (%d/%d)\n", szRead, sizeof(TEngineMsg));
		
		switch(Msg.Type)
		{
			case MESSAGE_TYPE_UPDATE:
			{
				LOG_DEBUG("received message: UPDATE\n");
				
				if(Auto)
				{
					if(Activated)
						SendMessageToRobot(Socket, MESSAGE_TYPE_ACTIVATE, 0);
					else
						SendMessageToRobot(Socket, MESSAGE_TYPE_DEACTIVATE, 0);
					
					if(Charging)
						SendMessageToRobot(Socket, MESSAGE_TYPE_CHARGE_ON, 0);
					else
						SendMessageToRobot(Socket, MESSAGE_TYPE_CHARGE_OFF, 0);
				}
				
				break;
			}
			
			case MESSAGE_TYPE_DEACTIVATE:
			{
				LOG_DEBUG("received message: DEACTIVATE\n");
				Activated = 0;
				DeactivateRequestTime = 0;
				break;
			}
			
			case MESSAGE_TYPE_CHARGE_STOP:
			{
				LOG_DEBUG("received message: CHARGE_STOP\n");
				if(Auto)
				{
					LOG_DEBUG("robot state: activated=%d, charging=%d\n", Activated, Charging);
					if(!Activated)
					{
						Time_Sleep(500);
						if(Charging)
						{
							SendMessageToRobot(Socket, MESSAGE_TYPE_CHARGE_OFF, 0);
							Charging = 0;
						}
						SendMessageToRobot(Socket, MESSAGE_TYPE_ACTIVATE, 0);
						Activated = 1;
					}
				}
				
				break;
			}
			
			case MESSAGE_TYPE_BASE_FIND:
			{
				LOG_DEBUG("received message: BASE_FIND\n");
				SearchingBase = 1;
				break;
			}
			
			case MESSAGE_TYPE_BASE_FIND_CANCEL:
			{
				LOG_DEBUG("received message: BASE_FIND_CANCEL\n");
				SearchingBase = 0;
				break;
			}
			
			case MESSAGE_TYPE_MOVE:
			{
				int Left, Right;
				
				Left = ((int)Msg.Value >> 16);
				Right = (int)(short)(Msg.Value & 0x0000ffff);
				
				LOG_DEBUG("received message: MOVE [%d %d]\n", Left, Right);
				
				break;
			}
			
			default:
			{
				LOG_DEBUG("error: unhandled message [%d]\n", Msg.Type);
				break;
			}
		}
	}
	
	
	if(!Background && StdInFD >= 0 && FD_ISSET(StdInFD, &ReadFD))
	{
		char Line[256];
		
		Line[0] = 0;
		fgets(Line, sizeof(Line) - 1, stdin);
		
		String_Trim(Line, 0);
		
		if(Line[0])
		{
			char *Trail = NULL;
			
			memset(&Msg, 0, sizeof(TEngineMsg));
			
			if(String_StartsWithEx(Line, "help", &Trail))
			{
				LOG_DEBUG("handled commands:\n");
				
				LOG_DEBUG("  activate\n");
				LOG_DEBUG("  deactivate\n");
				LOG_DEBUG("  battery_charged\n");
				LOG_DEBUG("  battery_level <n%%>\n");
				LOG_DEBUG("  base_not_found\n");
				LOG_DEBUG("  charge_on\n");
				LOG_DEBUG("  charge_off\n");
				
				LOG_DEBUG("  help\n");
				LOG_DEBUG("  exit\n");
				
				return 1;
			}
			else if(String_StartsWithEx(Line, "exit", &Trail))
			{
				return 0;
			}
			else if(String_StartsWithEx(Line, "activate", &Trail))
			{
				Msg.Type = MESSAGE_TYPE_ACTIVATE;
			}
			else if(String_StartsWithEx(Line, "deactivate", &Trail))
			{
				Msg.Type = MESSAGE_TYPE_DEACTIVATE;
			}
			else if(String_StartsWithEx(Line, "battery_charged", &Trail))
			{
				Msg.Type = MESSAGE_TYPE_BATTERY_CHARGED;
			}
			else if(String_StartsWithEx(Line, "battery_level", &Trail))
			{
				int Level = -1;
				
				if(sscanf(Trail, "%d", &Level) != 1)
					return 1;
				
				if(Level < 0 || Level > 100)
					return 1;
				
				Msg.Type = MESSAGE_TYPE_BATTERY_LEVEL;
				Msg.Value = Level;
			}
			else if(String_StartsWithEx(Line, "base_not_found", &Trail))
			{
				Msg.Type = MESSAGE_TYPE_BASE_NOT_FOUND;
				
			}
			else if(String_StartsWithEx(Line, "charge_on", &Trail))
			{
				Msg.Type = MESSAGE_TYPE_CHARGE_ON;
			}
			else if(String_StartsWithEx(Line, "charge_off", &Trail))
			{
				Msg.Type = MESSAGE_TYPE_CHARGE_OFF;
			}
			else
			{
				//LOG_DEBUG("Unhandled message [%s]\n", Line);
				return 1;
			}
			
			SendMessageToRobot(Socket, Msg.Type, Msg.Value);
			//LOG_DEBUG("sending message [%d][%d|%d]\n", Msg.Type, (Msg.Value >> 16) & 0x0000ffff, Msg.Value & 0x0000ffff);
			//Net_SendTo(Socket, (BYTE*)&Msg, sizeof(TEngineMsg), htonl(INADDR_LOOPBACK), htons(ENGINE_WRITE_PORT));
		}
	}
	
	return 1;
}


int BecomeDaemon(void)
{
	signal(SIGHUP, SIG_IGN);
	signal(SIGUSR1, SIG_IGN);
	signal(SIGPIPE, SIG_IGN);
	
	int devnull;
	
	/* Make ourselves a daemon. */
	switch(fork())
	{
		case 0:
 			break;
		
		case -1:
		{
			LOG_DEBUG("error: fork");
  			exit(0);
 		}

 		default:
		{
  			exit(0);
 		}
	}
	
	setsid();
	
	/* If we're running as a daemon, close the default file descriptors, AFTER forking. */
	
	devnull = open("/dev/null", O_RDWR);
	if(devnull < 0)
		exit(1);
	
	dup2(devnull, STDIN_FILENO);
	dup2(devnull, STDOUT_FILENO);
	dup2(devnull, STDERR_FILENO);
	close(devnull);
	
 	return 1;
}


int main(int nArgs, char **Args)
{
	TParser_Arg ArgParser[] = {
		{"-a", "--auto", "auto reply mode", "", &Auto, ARG_TYPE_FLAG, 0},
		{NULL, "--battery-decrease-by", "x/1000, every 10 seconds", "", &BatteryDecreaseBy, ARG_TYPE_INT, 0},
		{NULL, "--battery-increase-by", "x/1000, every second", "", &BatteryIncreaseBy, ARG_TYPE_INT, 0},
		{"-b", "--background", "fork into background", "", &Background, ARG_TYPE_FLAG, 0},
		{NULL,	NULL,	NULL, NULL, 0, 0}
	};
	int Socket = -1;
	
	
	if(!Parser_GrabArgs(ArgParser, nArgs-1, Args+1))
	{
		Parser_GrabArgs(ArgParser, -2, NULL);
		return -1;
	}
	
	
	{
		TLog Log;
		
		Log.Padding = 50;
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
	
	if(Background)
	{
		if(!BecomeDaemon())
			return 0;
	}
	
	Net_Init();
	
	Socket = Net_OpenUDPSocket();
	if(Socket < 0)
	{
		LOG_DEBUG("error: Net_OpenUDPSocket\n");
		goto _end_;
	}
	
	if(!Net_BindSocket(Socket, htonl(INADDR_LOOPBACK), htons(ENGINE_READ_PORT)))
	{
		LOG_DEBUG("error: Net_OpenUDPSocket\n");
		goto _end_;
	}
	LOG_DEBUG("reading messages on 127.0.0.1:%d\n", ENGINE_READ_PORT);
	LOG_DEBUG("sending messages on 127.0.0.1:%d\n", ENGINE_WRITE_PORT);
	
	LOG_DEBUG("type help for handled commands, exit to quit\n");
	
	if(Auto)
	{
		if(Activated)
			SendMessageToRobot(Socket, MESSAGE_TYPE_ACTIVATE, 0);
		else
			SendMessageToRobot(Socket, MESSAGE_TYPE_DEACTIVATE, 0);
		
		if(Charging)
			SendMessageToRobot(Socket, MESSAGE_TYPE_CHARGE_ON, 0);
		else
			SendMessageToRobot(Socket, MESSAGE_TYPE_CHARGE_OFF, 0);
	}
	
	while(1)
	{
		if(!Loop(Socket))
			break;
	}
	
_end_:
	Net_CloseSocket(&Socket);
	
	Net_Cleanup();
	
	return 0;
}
