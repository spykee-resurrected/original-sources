#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>


#ifdef WIN32
#include <windows.h>
#endif


#include <NatTravClient.h>
#include <Comm.h>
#include <PortForwarding.h>
#include <NetHelpers.h>
#include <Log.h>
#include <Types.h>
#include <Macros.h>


#define TIMEOUT_TCP_CONNECT   5


#define STATUS_OPEN          0
#define STATUS_UNCONNECTED   1
#define STATUS_FAILED        2
#define STATUS_CONNECTED     3


static char TmpIPBuf[20];
#define INT_TO_IP(ip)	(Net_DwordToIP(ip, TmpIPBuf))

static int NOW;


static int PortForwarding_ConnectTCP(T_PortForwarding * pPortForwarding, int * Socket, uint32 dwIP, uint16 wPort)
{
	LOG_TRACE();

	*Socket = Net_OpenTCPSocket();
	if(*Socket < 0)
	{
		LOG_DEBUG("PortFwd: error: Net_OpenTCPSocket()\n");
		return 0;
	}

	if(!Net_BindSocket(*Socket, htonl(INADDR_ANY), htons(0)))
	{
		LOG_DEBUG("PortFwd: error: Net_BindSocket()\n");
		return 0;
	}

	if(!Net_ConnectNonBlock(*Socket, dwIP, wPort))
	{
		LOG_DEBUG("PortFwd: error: Net_ConnectNonBlock()\n");
		return 0;
	}

	LOG_DEBUG("PortFwd: connecting to %s:%d\n", INT_TO_IP(dwIP), ntohs(wPort));

	return 1;
}


T_PortForwarding * PortForwarding_Open()
{
	T_PortForwarding * pPortForwarding;

	LOG_TRACE();

	pPortForwarding = malloc(sizeof(T_PortForwarding));
	memset(pPortForwarding, 0, sizeof(T_PortForwarding));

	pPortForwarding->ListenSocket = -1;
	pPortForwarding->ConnSocket = -1;

	return pPortForwarding;
}


int PortForwarding_Setup(T_PortForwarding * pPortForwarding, uint16 NATPort, uint16 HostPort)
{
	LOG_TRACE();
	
	pPortForwarding->NATPort = NATPort;
	pPortForwarding->HostPort = HostPort;

	LOG_DEBUG("PortFwd: NATPort: %d, HostPort: %d\n", pPortForwarding->NATPort, pPortForwarding->HostPort);

	pPortForwarding->Status = STATUS_UNCONNECTED;
	pPortForwarding->TimeOfLastEvent = NOW;

	return 1;
}


int PortForwarding_Loop(T_PortForwarding * pPortForwarding, TPacket ** pPktToCB)
{
	int MaxFD=0, Result;
	fd_set SelectFD;
	struct timeval TV;
	uint32 dwIP;
	uint16 wPort;
	
	//LOG_TRACE();

	NOW = time(NULL);

	// if ready to accept a connection
	if(pPortForwarding->ListenSocket >= 0)
	{
		MaxFD = 0;
		TV.tv_sec = 0;
		TV.tv_usec = 0;
		
		FD_ZERO(&SelectFD);
		FD_SET(pPortForwarding->ListenSocket, &SelectFD);
		MaxFD = MAX(pPortForwarding->ListenSocket, MaxFD);

		Result = select(MaxFD+1, &SelectFD, NULL, NULL, &TV);

		if(Result < 0)
		{
#ifdef LINUX
			if(Net_GetLastError()==EINTR || Net_GetLastError()==EAGAIN)
				return 1;
#else
			if(Net_GetLastError()==WSAEINTR)
				return 1;
#endif
			LOG_DEBUG("PortFwd: error: select(): %s\n", strerror(Net_GetLastError()));
			return 0;
		}

		else if(Result == 0)
		{
			// check if incoming connection timed out
			if(NOW - pPortForwarding->TimeOfLastEvent > TIMEOUT_TCP_CONNECT+1)
			{
				Net_CloseSocket(&pPortForwarding->ListenSocket);
				pPortForwarding->Status = STATUS_FAILED;
				pPortForwarding->TimeOfLastEvent = NOW;
			}
		}

		else if(Result > 0)
		{
			LOG_DEBUG("PortFwd: connection received\n");
			if(!Net_Accept(pPortForwarding->ListenSocket, &pPortForwarding->ConnSocket, &dwIP, &wPort))
			{
				LOG_DEBUG("PortFwd: error: Net_Accept()\n");
				return 0;
			}
			if(!Net_SetOptionBlock(pPortForwarding->ConnSocket, 0))
			{
				LOG_DEBUG("PortFwd: error: Net_SetOptionBlock()\n");
				return 0;
			}

			pPortForwarding->Status = STATUS_CONNECTED;
			pPortForwarding->TimeOfLastEvent = NOW;
		}
	}

	// if making the connection
	else if(pPortForwarding->ConnSocket >= 0)
	{		
		Result = Net_CheckNonBlockConnect(pPortForwarding->ConnSocket);
		switch(Result)
		{
			case 0:
					if(NOW - pPortForwarding->TimeOfLastEvent < TIMEOUT_TCP_CONNECT)  // still pending
						break;

			case -1:
					LOG_DEBUG("PortFwd: Net_CheckNonBlockConnect() failed\n");
					Net_CloseSocket(&pPortForwarding->ConnSocket);
					pPortForwarding->TimeOfLastEvent = NOW;

					// send failure report to CB
					Comm_CreatePktType0(pPktToCB, PACKET_CONNECTION_FAILED);

					pPortForwarding->Status = STATUS_FAILED;
					pPortForwarding->TimeOfLastEvent = NOW;

					break;

			case 1:
					// connect successful
					LOG_DEBUG("PortFwd: DC to target succeeded\n");
					pPortForwarding->Status = STATUS_CONNECTED;
					pPortForwarding->TimeOfLastEvent = NOW;
					return 1;

			default:
					LOG_DEBUG("PortFwd: error: Net_CheckNonBlockConnect()\n");
					return 0;
		}
	}

	return 1;
}


int PortForwarding_RecvCBMsg(T_PortForwarding * pPortForwarding, TPacket * pRcvdPkt, TPacket ** pPktToCB)
{
	LOG_TRACE();

	NOW = time(NULL);
	
	if(!pRcvdPkt || !pPktToCB)
	{
		LOG_DEBUG("PortFWD: invalid pointer\n");
		return 1;
	}

	switch(pRcvdPkt->Type)
	{
		case PACKET_NO_PORT_FWD:
			if(pPortForwarding->NATPort == 0 || pPortForwarding->HostPort == 0)
			{
				if(!Comm_CreatePktType0(pPktToCB, PACKET_NO_PORT_FWD))
					return 0;
			}
			else	// port forwarding enabled
			{
				// open TCP socket to recv direct connection from initiator
				pPortForwarding->ListenSocket = Net_OpenTCPSocket();
				if(!Net_BindSocket(pPortForwarding->ListenSocket, htonl(INADDR_ANY), htons(pPortForwarding->HostPort)))
				{
					LOG_DEBUG("PortFwd: error: Net_BindSocket()\n");
					return 0;
				}
				if(!Net_Listen(pPortForwarding->ListenSocket, 1))
				{
					LOG_DEBUG("PortFwd: error: Net_Listen()\n");
					return 0;
				}

				// send reply to CB
				if(!Comm_CreatePktType1(pPktToCB, PACKET_PORT_FWD_RDY, pPortForwarding->NATPort))
					return 0;
			}

			pPortForwarding->Status = STATUS_UNCONNECTED;
			pPortForwarding->TimeOfLastEvent = NOW;

			break;

		case PACKET_TRY_DIRECT_CONN:
		{	
			TPktAttr * IPAttr, * PortAttr;
			uint32 dwIP;
			uint16 wPort;
					
			Packet_GetAttr(pRcvdPkt, PACKET_ATTR_ID_IP, &IPAttr);
			Packet_GetAttr(pRcvdPkt, PACKET_ATTR_ID_PORT, &PortAttr);
			if(!IPAttr || !PortAttr)
			{
				LOG_DEBUG("PortFwd: incorrect packet format\n");
				break;
			}
					
			memcpy(&dwIP, IPAttr->Data, IPAttr->szData);
			memcpy(&wPort, PortAttr->Data, PortAttr->szData);
			
			if(!PortForwarding_ConnectTCP(pPortForwarding, &pPortForwarding->ConnSocket, dwIP, wPort))
			{
				LOG_DEBUG("PortFwd: error: PortForwarding_ConnectTCP()\n");
				return 0;
			}

			pPortForwarding->Status = STATUS_UNCONNECTED;
			pPortForwarding->TimeOfLastEvent = NOW;

			// close listen socket if it was open
			Net_CloseSocket(&pPortForwarding->ListenSocket);

			break;
		}

		default:
			LOG_DEBUG("Target: incorrect msg type\n");
			break;
	}

	return 1;
}


int PortForwarding_Close(T_PortForwarding * pPortForwarding)
{
	if(!pPortForwarding)
		return 0;

	//close sockets
	Net_CloseSocket(&pPortForwarding->ListenSocket);
	Net_CloseSocket(&pPortForwarding->ConnSocket);

	free(pPortForwarding);

	return 1;
}

