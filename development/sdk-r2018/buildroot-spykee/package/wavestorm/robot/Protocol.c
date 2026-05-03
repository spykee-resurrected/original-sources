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

#include <NetHelpers.h>
#include <Protocol.h>
#include <Log.h>
#include <Robot.h>
#include <Macros.h>

#include <netinet/ip.h> /* superset of previous */
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/types.h>

//#undef LOG_DEBUG
//#define LOG_DEBUG(...)	do {} while(0)


static int PK_ReadPlain(int Socket, BYTE *pType, BYTE *Buffer, int *pszBuffer)
{
	char Header[PACKET_HEADER_SIZE];
	int szRead, szToRead;
	WORD szData;
	BYTE Type;
	
	
	szToRead = PACKET_HEADER_SIZE;
	while(szToRead)
	{
		szRead = Net_Read(Socket, (char*)&Header + PACKET_HEADER_SIZE - szToRead, szToRead);
		if(szRead <= 0)
		{
			LOG_DEBUG("error: Net_Read(): %d\n", Net_GetLastError());
			return 0;
		}
		szToRead -= szRead;
	}
	
	/*
	szRead = Net_Read(Socket, &Header, PACKET_HEADER_SIZE);
	if(szRead <= 0)
	{
		LOG_DEBUG("error: Net_Read()\n");
		return 0;
	}
	*/
	
	if(memcmp(&Header[0], PACKET_SIGNATURE, 2) != 0)
	{
		LOG_DEBUG("error: invalid packet signature\n");
		return 0;
	}
	
	Type = Header[2];
	memcpy(&szData, &Header[3], 2);
	szData = ntohs(szData);
	
	LOG_DEBUG("received packet: type %d, data-size = %d\n", Type, szData);
	
	if(szData > PACKET_DATA_SIZE_MAX)
	{
		LOG_DEBUG("error: packet size exceeded\n");
		return 0;
	}
	
	if(szData > *pszBuffer)
	{
		LOG_DEBUG("error: packet size exceeded\n");
		return 0;
	}
	
	// fixme: timeout
	szToRead = szData;
	while(szToRead)
	{
		szRead = Net_Read(Socket, Buffer + szData - szToRead, szToRead);
		if(szRead <= 0)
		{
			LOG_DEBUG("error: Net_Read(): %d\n", Net_GetLastError());
			return 0;
		}
		szToRead -= szRead;
	} 
	
	*pType = Type;
	*pszBuffer = szData;
	
	return 1;
}


static int PK_ReadSSL(SSL *SSL_Session, BYTE *pType, BYTE *Buffer, int *pszBuffer)
{
	char Header[PACKET_HEADER_SIZE];
	int szRead, szToRead;
	WORD szData;
	BYTE Type;
	
	
	szToRead = PACKET_HEADER_SIZE;
	while(szToRead)
	{
		szRead = SSL_read(SSL_Session, &Header + PACKET_HEADER_SIZE - szToRead, szToRead);
		if(szRead <= 0)
		{
			LOG_DEBUG("error: Net_Read(): %d\n", Net_GetLastError());
			return 0;
		}
		szToRead -= szRead;
	}
	
	//LOG_DEBUG("read %d/%d bytes\n", szRead, PACKET_HEADER_SIZE);
	
	// if data is not enough to read header
	if(szRead < PACKET_HEADER_SIZE)
	{
		LOG_DEBUG("error: header truncated\n");
		return 0;
	}
	
	if(memcmp(&Header[0], PACKET_SIGNATURE, 2) != 0)
	{
		LOG_DEBUG("error: invalid packet signature\n");
		return 0;
	}
	
	Type = Header[2];
	memcpy(&szData, &Header[3], 2);
	szData = ntohs(szData);
	
	LOG_DEBUG("received packet: type %d, data-size = %d\n", Type, szData);
	
	if(szData > PACKET_DATA_SIZE_MAX)
	{
		LOG_DEBUG("error: packet size exceeded\n");
		return 0;
	}
	
	if(szData > *pszBuffer)
	{
		LOG_DEBUG("error: packet size exceeded\n");
		return 0;
	}
	
	// fixme: timeout
	szToRead = szData;
	while(szToRead)
	{
		szRead = SSL_read(SSL_Session, Buffer + szData - szToRead, szToRead);
		if(szRead <= 0)
		{
			LOG_DEBUG("error: SSL_read()\n");
			return 0;
		}
		szToRead -= szRead;
	}
	
	*pType = Type;
	*pszBuffer = szData;
	
	return 1;
}


static int PK_WritePlain(int Socket, BYTE Type, BYTE *Buffer, int szBuffer)
{
	char Header[PACKET_HEADER_SIZE];
	int szWrite, szToWrite;
	WORD szData;
	int sock_opt = 1;
	
	
	LOG_DEBUG("sending packet: type %d, data-size = %d\n", Type, szBuffer);
	
	if(setsockopt(Socket, SOL_TCP, TCP_CORK, &sock_opt, sizeof(int)) == -1)
		LOG_DEBUG("error: setsockopt()\n");	
	
	memcpy(&Header[0], PACKET_SIGNATURE, 2);
	
	Header[2] = Type;
	
	szData = szBuffer;
	szData = htons(szData);
	memcpy(&Header[3], &szData, 2);
	
	
	szWrite = Net_Write(Socket, (char*)&Header, PACKET_HEADER_SIZE);
	if(szWrite <= 0)
	{
		LOG_DEBUG("error: Net_Write(): %d\n", Net_GetLastError());
		return 0;
	}
	
	// fixme: timeout
	szToWrite = szBuffer;
	while(szToWrite)
	{
		szWrite = Net_Write(Socket, Buffer + szBuffer - szToWrite, szToWrite);
		if(szWrite <= 0)
		{
			LOG_DEBUG("error: Net_Write(): %d\n", Net_GetLastError());
			return 0;
		}
		szToWrite -= szWrite;
	}
	
	if(setsockopt(Socket, SOL_TCP, TCP_NODELAY, &sock_opt, sizeof(int)) == -1)
		LOG_DEBUG("error: setsockopt()\n");	
	
	return 1;
}


static int PK_WriteSSL(SSL *SSL_Session, BYTE Type, BYTE *Buffer, int szBuffer)
{
	char Header[PACKET_HEADER_SIZE];
	int szWrite, szToWrite;
	WORD szData;
	
	
	LOG_DEBUG("sending packet: type %d, data-size = %d\n", Type, szBuffer);
	
	memcpy(&Header[0], PACKET_SIGNATURE, 2);
	
	Header[2] = Type;
	
	szData = szBuffer;
	szData = htons(szData);
	memcpy(&Header[3], &szData, 2);
	
	
	szWrite = SSL_write(SSL_Session, &Header, PACKET_HEADER_SIZE);
	if(szWrite <= 0)
	{
		LOG_DEBUG("error: SSL_write()\n");
		return 0;
	}
	
	// fixme: implement full writing, if truncated
	szToWrite = szBuffer;
	while(szToWrite)
	{
		szWrite = SSL_write(SSL_Session, Buffer + szBuffer - szToWrite, szToWrite);
		if(szWrite <= 0)
		{
			LOG_DEBUG("error: SSL_write()\n");
			return 0;
		}
		szToWrite -= szWrite;
	}
	
	return 1;
}


int PK_Read(TPKConnection *Connection, BYTE *pType, BYTE *Buffer, int *pszBuffer)
{
	if(!Connection || !pType || !Buffer || !pszBuffer)
	{
		LOG_DEBUG("error: invalid arguments\n");
		return 0;
	}
	
	if(Connection->SSL_Session)
	{
		LOG_DEBUG("reading ssl packet\n");
		//return PK_ReadPlain(Connection->SSL_Session->rbio->num, pType, Buffer, pszBuffer);
		return PK_ReadSSL(Connection->SSL_Session, pType, Buffer, pszBuffer);
	}
	
	LOG_DEBUG("reading plain packet\n");
	return PK_ReadPlain(Connection->Socket, pType, Buffer, pszBuffer);
}


int PK_Write(TPKConnection *Connection, BYTE Type, BYTE *Buffer, int szBuffer)
{
	if(!Connection)
	{
		LOG_DEBUG("error: invalid arguments\n");
		return 0;
	}
	
	if(Connection->SSL_Session)
	{
		LOG_DEBUG("writing ssl packet\n");
		//return PK_WritePlain(Connection->SSL_Session->rbio->num, Type, Buffer, szBuffer);
		return PK_WriteSSL(Connection->SSL_Session, Type, Buffer, szBuffer);
	}
	
	LOG_DEBUG("writing plain packet\n");
	return PK_WritePlain(Connection->Socket, Type, Buffer, szBuffer);
}


int PK_HavePendingData(TPKConnection *Connection)
{
	int MaxFD, Result;
	fd_set ReadFD;
	struct timeval TV;
	
	
	//TRACE();
	
	if(!Connection || (!Connection->SSL_Session && Connection->Socket < 0))
	{
		LOG_DEBUG("error: invalid arguments\n");
		return -1;
	}
	
	if(Connection->SSL_Session)
	{
		// test if we have pendiing data on ssl cache
		//LOG_DEBUG("test ssl pending data\n");
		if(SSL_pending(Connection->SSL_Session))
			return 1;
		
		// then, if we have no data, fallback to socket test
		//return 0;
	}
	
	//LOG_DEBUG("test socket pending data\n");
	
	// no? use select to see if data is available on socket
	if(Connection->Socket >= 0)
	{
		MaxFD = 0;
		
		// wait for incoming packet
		FD_ZERO(&ReadFD);
		
		// add local socket
		FD_SET(Connection->Socket, &ReadFD);
		MaxFD = MAX(Connection->Socket, MaxFD);
		
		// return immediatly
		TV.tv_sec = 0;
		TV.tv_usec = 0;
		
		Result = select(MaxFD + 1, &ReadFD, NULL, NULL, &TV);
		if(Result == 0)
			return 0;
		
		if(Result < 0)
		{
			LOG_DEBUG("error: select()\n");
			return -1;
		}
		
		// this test is not needed
		if(FD_ISSET(Connection->Socket, &ReadFD))
			return 1;
	}
	
	return 0;
}
