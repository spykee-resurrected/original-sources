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

#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>

#include <Discover.h>
#include <NetHelpers.h>
#include <Macros.h>
#include <Log.h>


int Discover_Server(int Port, DiscoverCallback Callback)
{
	int k, Socket, MaxFD, szRead, szWrite, lBuffer, Result;
	fd_set ReadFD;
	struct sockaddr_in Addr;
	char Buffer[1024];
	struct timeval TV;
	
	
	LOG_DEBUG("discover: start server\n");
	
	Socket = Net_OpenUDPSocket();
	
	if(!Net_BindSocket(Socket, INADDR_ANY, htons(Port)))
		return 0;
	
	while(1)
	{
		MaxFD = 0;
		
		// wait for incoming packet
		FD_ZERO(&ReadFD);
		
		// add udp socket
		FD_SET(Socket, &ReadFD);
		MaxFD = MAX(Socket, MaxFD);
		
		TV.tv_sec = 0;
		TV.tv_usec = 500*1000;
		Result = select(MaxFD + 1, &ReadFD, NULL, NULL, NULL);
		if(Result == 0)
			continue;
		
		if(Result < 0)
		{
			// fixme
			if(Net_GetLastError())
				return 0;
			
			LOG_DEBUG("\033[01;31merror\033[00m: select()\n");
			return 0;
		}
		
		if(FD_ISSET(Socket, &ReadFD))
		{
			memset(&Addr, 0, sizeof(Addr));
			k = sizeof(Addr);
			szRead = recvfrom(Socket, Buffer, sizeof(Buffer), 0, (struct sockaddr*)&Addr, (socklen_t*)&k);
			LOG_DEBUG("discover: received %d bytes from %s:%d\n", szRead, inet_ntoa(Addr.sin_addr), ntohs(Addr.sin_port));
			if(szRead < 0)
			{
				LOG_DEBUG("\033[01;31merror\033[00m: recvfrom(): %s\n", strerror(errno));
				continue;
			}
			
			if(memcmp(&Buffer[0], DISCOVER_MAGIC, 4) != 0)
				continue;
			
			if(Buffer[4] != DISCOVER_PACKET_TYPE_REQUEST)
				continue;
			
			{
				int lInfo = 0;
				char Info[1024];
				
				memcpy(&Buffer[0], DISCOVER_MAGIC, 4);
				Buffer[4] = DISCOVER_PACKET_TYPE_REPLY;
				
				lInfo = Callback(Info, sizeof(Info) - 5);
				
				Buffer[5] = lInfo;
				memcpy(&Buffer[6], Info, lInfo);
				lBuffer = 6 + lInfo;
				
				szWrite = sendto(Socket, Buffer, lBuffer, 0, (struct sockaddr *)&Addr, sizeof(Addr));
				LOG_DEBUG("send %d bytes to %s:%d\n", szWrite, inet_ntoa(Addr.sin_addr), ntohs(Addr.sin_port));
			}
		}
	}
	
	LOG_DEBUG("discover: stop server\n");
	
	return 1;
}
