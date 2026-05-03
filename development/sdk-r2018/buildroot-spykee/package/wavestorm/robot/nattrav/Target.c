#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef	WIN32
#include <windows.h>
#endif

#include <NatTravClient.h>
#include <Comm.h>
#include <Target.h>
#include <NetHelpers.h>
#include <Log.h>
#include <Types.h>
#include <Macros.h>
#include <Strings.h>
//#include <Request.h>



// Status
#define STATUS_OPEN          0
#define STATUS_KEEP_ALIVE    1
#define STATUS_CONNECT_CB    2
#define STATUS_WAITING       3
#define STATUS_CONNECTED     4


// Timeouts
#define TIMEOUT_REPLY          5
#define TIMEOUT_HELLO         15
#define TIMEOUT_TCP_CONNECT    2
#define TIMEOUT_NO_ACTIVITY  330  // pkt from cb is expected every 300 seconds
#define TIMEOUT_TCP           15

#define NB_OF_RETRIES    2

static char TmpIPBuf[20];
#define INT_TO_IP(ip)	(Net_DwordToIP(ip, TmpIPBuf))

static uint32 NOW = 0;


static int Target_ConnectTCP(T_Target * pTarget, int * Socket, uint32 dwIP, uint16 wPort)
{
	LOG_TRACE();

	*Socket = Net_OpenTCPSocket();
	if(*Socket < 0)
	{
		return 0;
	}

	if(!Net_BindSocket(*Socket, htonl(INADDR_ANY), htons(0)))
	{
		return 0;
	}

	if(!Net_ConnectNonBlock(*Socket, dwIP, wPort))
	{
		return 0;
	}

	LOG_DEBUG("Target: connecting to %s:%d\n", INT_TO_IP(dwIP), ntohs(wPort));

	return 1;
}


static int Target_KeepAlive(T_Target * pTarget, int * Error)
{
	int MaxFD=0, Result, Recv;
	fd_set SelectFD;
	struct timeval TV;
	uint32 dwIP;
	uint16 wPort;
	TPacket * pPacket;
	
	
	// LOG_TRACE();
	
	// udp connect to CB
	if(pTarget->UDPSocket < 0)
	{
		// open UDP socket to send hello msgs to connection broker
		pTarget->UDPSocket = Net_OpenUDPSocket();
		if(pTarget->UDPSocket < 0)
		{
			*Error = ERROR_OTHER;
			LOG_DEBUG("Target: error: Net_OpenUDPSocket()\n");
			return 0;
		}

		if(!Net_BindSocket(pTarget->UDPSocket, htonl(INADDR_ANY), htons(0)))
		{
			*Error = ERROR_OTHER;
			LOG_DEBUG("Target: error: Net_BindSocket()\n");
			return 0;
		}
		
		if(!Net_Connect(pTarget->UDPSocket, pTarget->dwCBIP, htons(pTarget->UDPPort)))
		{
			*Error = ERROR_OTHER;
			LOG_DEBUG("Target: error: Net_Connect()\n");
			return 0;
		}

		LOG_DEBUG("Target: UDP socket connected to %s:%d\n", INT_TO_IP(pTarget->dwCBIP), pTarget->UDPPort);
		
		pTarget->TimeOfLastEvent = NOW;
		pTarget->TimeOfLastHello = NOW;

		// send PACKET_AUTH_REQUEST
		return Comm_SendMsgTypeLSD(pTarget->UDPSocket, PACKET_AUTH_REQUEST, pTarget->Login, pTarget->Service, pTarget->Domain, pTarget->dwCBIP, htons(pTarget->UDPPort));
	}


	// check if UDP data has been received
	FD_ZERO(&SelectFD);
	FD_SET(pTarget->UDPSocket, &SelectFD);
	MaxFD = MAX(pTarget->UDPSocket, MaxFD);

	TV.tv_sec = 0;
	TV.tv_usec = 0;

	Result = select(MaxFD+1, &SelectFD, NULL, NULL, &TV);

	if(Result<0)
	{
#ifdef LINUX
		if(Net_GetLastError()==EINTR || Net_GetLastError()==EAGAIN)
			return 1;
#else
		if(Net_GetLastError()==WSAEINTR)
			return 1;
#endif

		LOG_DEBUG("Target: error: select(): %s\n", strerror(Net_GetLastError()));
		*Error = ERROR_COMM;
		return 0;
	}


	// check if data was received
	if(FD_ISSET(pTarget->UDPSocket, &SelectFD))
	{
		Recv = Comm_RecvFromUDPSocket(pTarget->UDPSocket, &pPacket, &dwIP, &wPort);
		if(Recv <= 0)
		{
			LOG_DEBUG("Target: error: Comm_RecvFromUDPSocket()\n");
			
			// use timeout to return an error
			// Net_CloseSocket(&pTarget->UDPSocket);			
			// *Error = ERROR_CANNOT_CONNECT;
			// return 0;
			return 1;
		}
		
		LOG_DEBUG("Target: UDP packet was sent by %s:%d\n", INT_TO_IP(dwIP), ntohs(wPort));
		
		// Do NOT return within switch statement OR destroy packet
		switch(pPacket->Type)
		{
			case PACKET_AUTH_CHALLENGE:
			{
				TPktAttr * pSaltAttr, * pUIDAttr;
				int Tmp;
				
				Packet_GetAttr(pPacket, PACKET_ATTR_ID_SALT, &pSaltAttr);
				Packet_GetAttr(pPacket, PACKET_ATTR_ID_UID, &pUIDAttr);
			
				if(!pSaltAttr || !pUIDAttr)
				{
					LOG_DEBUG("Target: incorrect packet format\n");
					break;
				}
				
				memcpy(pTarget->Salt, pSaltAttr->Data, pSaltAttr->szData);
				memcpy(&Tmp, pUIDAttr->Data, pUIDAttr->szData);
				pTarget->UID = ntohl(Tmp);
				
				if(!Comm_SendMsgTypeSPU(pTarget->UDPSocket, PACKET_AUTH_CHALLENGE, pTarget->Salt, pTarget->Password, pTarget->UID, dwIP, wPort))
				{
					*Error = ERROR_COMM;
					Packet_Destroy(pPacket);
					return 0;
				}
				
				pTarget->TimeOfLastEvent = NOW;
				
				break;
			}
				
			case PACKET_AUTH_FAILED:
			case PACKET_TARGET_NOT_FOUND:
				
				*Error = ERROR_INVALID_CREDENTIALS;
				Packet_Destroy(pPacket);
				return 0;
			
			case PACKET_CONNECT_CB:
			{
				TPktAttr * pSaltAttr, * pUIDAttr;
				int Tmp;
				
				Packet_GetAttr(pPacket, PACKET_ATTR_ID_SALT, &pSaltAttr);
				Packet_GetAttr(pPacket, PACKET_ATTR_ID_UID, &pUIDAttr);
				if(!pSaltAttr || !pUIDAttr)
				{
					LOG_DEBUG("Target: incorrect packet format\n");
					break;
				}
				
				memcpy(pTarget->Salt, pSaltAttr->Data, pSaltAttr->szData);
				memcpy(&Tmp, pUIDAttr->Data, pUIDAttr->szData);
				pTarget->UID = ntohl(Tmp);
				
				pTarget->TimeOfLastEvent = NOW;
				pTarget->Status = STATUS_CONNECT_CB;
				break;
			}

			default:
				LOG_DEBUG("Target: rcvd unknown msg type (%d), ignoring\n", pPacket->Type);
				break;
		}
		
		Packet_Destroy(pPacket);
	}


	// Handle timeouts
	
	// quit if no activity
	if(NOW - pTarget->TimeOfLastEvent > TIMEOUT_NO_ACTIVITY)
	{
		LOG_DEBUG("error: ERROR_TIMEOUT_CB\n");
		*Error = ERROR_TIMEOUT_CB;
		return 0;
	}
	
	// robot not authenticated yet
	if(pTarget->UID == -1)
	{
		// CB is not responding
		if((NOW - pTarget->TimeOfLastEvent) > TIMEOUT_REPLY)
		{
			LOG_DEBUG("Target: CB did not reply: no reply for %d/%d s\n", NOW - pTarget->TimeOfLastEvent, TIMEOUT_REPLY);
			Net_CloseSocket(&pTarget->UDPSocket);
			*Error = ERROR_CANNOT_CONNECT;
			return 0;
		}
	
		// send periodical requests
		if((NOW - pTarget->TimeOfLastHello) > 1)
		{
			Comm_SendMsgTypeLSD(pTarget->UDPSocket, PACKET_AUTH_REQUEST, pTarget->Login, pTarget->Service, pTarget->Domain, pTarget->dwCBIP, htons(pTarget->UDPPort));
			pTarget->TimeOfLastHello = NOW;
		}
	}
	
	// send periodical PACKET_KEEP_ALIVE
	if(pTarget->UID != -1 && NOW-pTarget->TimeOfLastHello > TIMEOUT_HELLO)
	{
		if(!Comm_SendMsgType1(pTarget->UDPSocket, PACKET_KEEP_ALIVE, pTarget->UID, pTarget->dwCBIP, htons(pTarget->UDPPort)))
		{
			*Error = ERROR_COMM;
			return 0;
		}
		pTarget->TimeOfLastHello = NOW;
	}

	return 1;
}


static int Target_ConnectToCB(T_Target * pTarget, int * Error)
{
	int Con;

	//LOG_TRACE();

	// tcp connect to CB
	if(pTarget->TCPSocket < 0)
	{
		if(!Target_ConnectTCP(pTarget, &pTarget->TCPSocket, pTarget->dwCBIP, htons(pTarget->TCPPort)))
		{
			*Error = ERROR_COMM;
			return 0;
		}

		pTarget->TimeOfLastEvent = NOW;
	}

	// check if connection is complete
	Con = Net_CheckNonBlockConnect(pTarget->TCPSocket);
	switch(Con)
	{
		case 0:
			if(NOW - pTarget->TimeOfLastEvent < TIMEOUT_TCP_CONNECT)  // still pending
				break;
			
		case -1:
			LOG_DEBUG("Target: Connect() failed\n");
			Net_CloseSocket(&pTarget->TCPSocket);
			pTarget->TimeOfLastEvent = NOW;
			*Error = ERROR_CANNOT_CONNECT;
			return 0;

		case 1:
			LOG_DEBUG("Target: Connection successful\n");
			Net_SetOptionBlock(pTarget->TCPSocket, 1);

			if(pTarget->Type == TYPE_TARGET)
			{
				if(!Comm_SendMsgTypeSPU(pTarget->TCPSocket, PACKET_CONNECTING_CB, pTarget->Salt, pTarget->Password, pTarget->UID, 0, 0))
				{
					*Error = ERROR_COMM;
					return 0;
				}
				
				pTarget->Status = STATUS_CONNECTED;
			}

			else if(pTarget->Type == TYPE_INITIATOR)
			{
				if(!Comm_SendMsgTypeLSD(pTarget->TCPSocket, PACKET_CONNECT_TARGET, pTarget->Login, pTarget->Service, pTarget->Domain, 0, 0))
				{
					*Error = ERROR_COMM;
					return 0;
				}
				
				pTarget->Status = STATUS_WAITING;
			}
			
			pTarget->TimeOfLastEvent = NOW;
			break;

		default:
			LOG_DEBUG("Target: Net_CheckNonBlockConnect() returned unhandled value\n");
			*Error = ERROR_OTHER;
			return 0;
	}

	return 1;
}


static int Target_WaitingAvailability(T_Target * pTarget, int * Error)
{
	int MaxFD=0, Result, Ret;
	fd_set SelectFD;
	struct timeval TV;
	TPacket * pPacket;

	// LOG_TRACE();

	FD_ZERO(&SelectFD);
	FD_SET(pTarget->TCPSocket, &SelectFD);
	MaxFD = MAX(pTarget->TCPSocket, MaxFD);

	TV.tv_sec = 0;
	TV.tv_usec = 0;

	Result = select(MaxFD+1, &SelectFD, NULL, NULL, &TV);

	if(Result<0)
	{
#ifdef LINUX
		if(Net_GetLastError()==EINTR || Net_GetLastError()==EAGAIN)
			return 1;
#else
		if(Net_GetLastError()==WSAEINTR)
			return 1;
#endif

		LOG_DEBUG("error: select(): %s\n", strerror(Net_GetLastError()));
		*Error = ERROR_COMM;
		return 0;
	}

	// check received data
	if(Result>0)
	{
		if(!Comm_RecvFromTCPSocket(pTarget->TCPSocket, &pPacket))
		{
			*Error = ERROR_COMM;
			return 0;
		}

		switch(pPacket->Type)
		{
			case PACKET_TARGET_NOT_FOUND:
				LOG_DEBUG("Target: Target '%s' not found\n", pTarget->Login);
				*Error = ERROR_TARGET_NOT_FOUND;
				Ret = 0;
				break;
				
			case PACKET_TARGET_NOT_AVAILABLE:
				LOG_DEBUG("Target: Target '%s' not available\n", pTarget->Login);
				*Error = ERROR_TARGET_NOT_AVAILABLE;
				Ret = 0;
				break;
				
			case PACKET_TARGET_AVAILABLE:
				LOG_DEBUG("Target: Target '%s' is available\n", pTarget->Login);
				pTarget->TimeOfLastEvent = NOW;
				Ret = 1;
				break;
				
			case PACKET_TARGET_READY:
				LOG_DEBUG("Target: Target '%s' is ready\n", pTarget->Login);
				pTarget->TimeOfLastEvent = NOW;
				Ret = 1;
				pTarget->Status = STATUS_CONNECTED;
				break;
				
			default:
				LOG_DEBUG("Target: rcvd unknown msg type, ignoring\n");
				*Error = ERROR_OTHER;
				Ret = 0;
				break;
		}
		
		Packet_Destroy(pPacket);
		return Ret;
	}

	return 1;
}


T_Target * Target_Open()
{
	T_Target * pTarget;

	LOG_TRACE();

	pTarget = malloc(sizeof(T_Target));
	memset(pTarget, 0, sizeof(T_Target));

	pTarget->UDPSocket = -1;
	pTarget->TCPSocket = -1;

	return pTarget;
}


int Target_Setup(T_Target * pTarget, uint8 Type, char * Login, char * Service, char * Domain, char * Password, char * CBHostName, int TCPPort, int UDPPort, int * Error)
{
	LOG_TRACE();

	NOW = time(NULL);

	pTarget->Type = Type;
	pTarget->TCPPort = TCPPort;
	pTarget->UDPPort = UDPPort;

	// init and create authentication string
	pTarget->Login = String_Duplicate(Login, strlen(Login));
	pTarget->Service = String_Duplicate(Service, strlen(Service));
	pTarget->Domain = String_Duplicate(Domain, strlen(Domain));
	
	if(pTarget->Type == TYPE_TARGET)
	{
		pTarget->Password = String_Duplicate(Password, strlen(Password));
		memset(&pTarget->Salt, 0, SALT_SIZE);
		pTarget->UID = -1;
	}

	// Get connection broker IP
	if(!Net_GetHostIP(CBHostName, &pTarget->dwCBIP))
	{
		LOG_DEBUG("Target: name '%s' could not be resolved\n", CBHostName);
		*Error = ERROR_SERVER_NAME;
		return 0;
	}

	if(pTarget->Type == TYPE_TARGET)
		pTarget->Status = STATUS_KEEP_ALIVE;
	else if(pTarget->Type == TYPE_INITIATOR)
		pTarget->Status = STATUS_CONNECT_CB;
	else
		return 0;

	return 1;
}


int Target_Loop(T_Target * pTarget, int * Error)
{
	int Result;

	//LOG_TRACE();

	// inits
	NOW = time(NULL);

	switch(pTarget->Status)
	{
		case STATUS_OPEN:
				LOG_DEBUG("Target: need to call setup first\n");
				return 0;

		case STATUS_KEEP_ALIVE:
				Result = Target_KeepAlive(pTarget, Error);
				break;

		case STATUS_CONNECT_CB:
				Result = Target_ConnectToCB(pTarget, Error);
				break;

		case STATUS_WAITING:
				Result = Target_WaitingAvailability(pTarget, Error);
				break;

		default:
				LOG_DEBUG("Target: Unknown status %d\n", pTarget->Status);
				return 0;
	}

	if(pTarget->TCPSocket > -1 && NOW-pTarget->TimeOfLastEvent > TIMEOUT_TCP)
	{
		pTarget->Status = STATUS_CONNECT_CB;
		Net_CloseSocket(&pTarget->TCPSocket);
		return 1;
	}

	return Result;
}


int Target_Close(T_Target * pTarget)
{
	LOG_TRACE();

	if(!pTarget)
		return 0;

	// close socket
	Net_CloseSocket(&pTarget->UDPSocket);
	Net_CloseSocket(&pTarget->TCPSocket);

	if(pTarget->Login)
		free(pTarget->Login);

	if(pTarget->Password)
		free(pTarget->Password);

	if(pTarget->Service)
		free(pTarget->Service);

	if(pTarget->Domain)
		free(pTarget->Domain);

	free(pTarget);

	return 1;
}

