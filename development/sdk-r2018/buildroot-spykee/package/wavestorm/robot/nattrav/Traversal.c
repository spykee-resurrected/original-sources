#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>


#ifdef WIN32
#include <windows.h>
#endif


#include <Comm.h>
#include <Traversal.h>
#include <NetHelpers.h>
#include <Log.h>
#include <Types.h>
#include <Macros.h>
#include <TimeTools.h>


// status
#define STATUS_OPEN           0
#define STATUS_WAITING        1
#define	STATUS_ATTEMPTING     2
#define	STATUS_ESTABLISHED    4
#define	STATUS_FAILED         8
#define	CONNECT_READY				 64
#define	CONNECT_GOING_ON		128

// timeouts
#define TO_WAITING       30
#define TO_ATTEMPTING    10
#define TO_ESTABLISHED   30

static char TmpIPBuf[20];
#define INT_TO_IP(ip)	(Net_DwordToIP(ip, TmpIPBuf))

static uint32 NOW = 0;



T_Traversal * Traversal_Open()
{
	T_Traversal *pTraversal;
	LOG_TRACE();

	pTraversal = malloc(sizeof(T_Traversal));
	memset(pTraversal, 0, sizeof(T_Traversal));

	pTraversal->ListenSocket = -1;
	pTraversal->ConnectedSocket = -1;

	return pTraversal;
}



static int Traversal_CreateSockets(T_Traversal * pTraversal, uint8 Flag, uint8 szConnectSocket)
{
	// flag = 1: ConnectSockets
	// flag = 2: ListenSocket
	// flag = 3: both

	int i;

	LOG_TRACE();

	// close listensocket and connectsockets
	if(Flag&1)
	{
		for(i = 0; i < pTraversal->szConnectSocket; i++)
		{
			Net_CloseSocket(&pTraversal->ConnectSocket[i]);
		}
	}
	if(Flag&2)
		Net_CloseSocket(&pTraversal->ListenSocket);

	// reallocate socket array and create sockets
	if(szConnectSocket > 0)
	{
		pTraversal->szConnectSocket = szConnectSocket;
		pTraversal->ConnectSocket = realloc(pTraversal->ConnectSocket, pTraversal->szConnectSocket * sizeof(int));
	}
	else
	{
		LOG_DEBUG("Traversal: error: szConnectSocket\n");
		return 0;
	}

	// open connect sockets
	if(Flag&1)
	{
		for(i = 0; i < pTraversal->szConnectSocket; i++)
		{
			pTraversal->ConnectSocket[i] = Net_OpenTCPSocket();
			if(pTraversal->ConnectSocket[i]<0)
			{
				LOG_DEBUG("Traversal: error: Net_OpenTCPSocket()\n");
				return 0;
			}

			if(!Net_BindSocket(pTraversal->ConnectSocket[i], pTraversal->dwLocalIP, pTraversal->wLocalPort))
			{
				LOG_DEBUG("Traversal: error: Net_BindSocket()\n");
				return 0;
			}

			LOG_DEBUG("Traversal: ConnectSocket[%d] ready to connect (fd %d)\n", i, pTraversal->ConnectSocket[i]);
		}

		pTraversal->SocketError = 0;
	}

	// open Listen socket
	if(Flag&2)
	{
		pTraversal->ListenSocket = Net_OpenTCPSocket();
		if(pTraversal->ListenSocket < 0)
		{
			LOG_DEBUG("Traversal: error: Net_OpenTCPSocket()\n");
			return 0;
		}

		if(!Net_BindSocket(pTraversal->ListenSocket, pTraversal->dwLocalIP, pTraversal->wLocalPort))
		{
			LOG_DEBUG("Traversal: error: Net_BindSocket()\n");
			return 0;
		}
		if(!Net_Listen(pTraversal->ListenSocket, 1))
		{
			LOG_DEBUG("Traversal: error: Net_Listen()\n");
			return 0;
		}

		LOG_DEBUG("Traversal: ListenSocket opened on Port %d\n", ntohs(pTraversal->wLocalPort));
	}

	return 1;
}


int Traversal_Setup(T_Traversal * pTraversal, uint32 dwLocalIP, uint16 wLocalPort, uint8 szConnectSocket, int ConnectDelay, TPacket ** pPktToCB)
{
	LOG_TRACE();

	pTraversal->dwLocalIP = dwLocalIP;
	pTraversal->wLocalPort = wLocalPort;
	pTraversal->ConnectDelay = ConnectDelay;

	// init time
	Time_GetTick();
	pTraversal->TimeOfLastConnect = 0;
	pTraversal->TimeOfLastEvent = time(NULL);

	// init random
	srand(time(NULL));
	
	// create sockets
	if(!Traversal_CreateSockets(pTraversal, 3, szConnectSocket))
	{
		return 0;
	}

	// reply to CB
	if(!Comm_CreatePktType2(pPktToCB, PACKET_TRAVERSAL_READY, pTraversal->dwLocalIP, pTraversal->wLocalPort))
		return 0;

	pTraversal->TimeOfLastEvent = time(NULL);
	pTraversal->Status = STATUS_WAITING;
	LOG_DEBUG("Traversal: STATUS_WAITING\n");
	
	return 1;
}


static int CmpStatus(uint32 CurrentStatus, uint32 Value)
{
	LOG_TRACE();

	if( (CurrentStatus & Value) == Value)
		return 1;

	return 0;
}


int Traversal_RecvCBMsg(T_Traversal * pTraversal, TPacket * pRcvdPkt, TPacket ** pPktToCB)
{
	LOG_TRACE();
	
	NOW = time(NULL);
	
	// todo: vérifier que les pointeurs sont corrects
	if(!pRcvdPkt || !pPktToCB)
	{
		LOG_DEBUG("Traversal: invalid pointer\n");
		return 1;
	}

	switch(pRcvdPkt->Type)
	{
		case PACKET_TRY_TRAVERSAL:
				if(CmpStatus(pTraversal->Status, STATUS_WAITING))
				{
					TPktAttr * IPAttr, * PortAttr;
					
					Packet_GetAttr(pRcvdPkt, PACKET_ATTR_ID_IP, &IPAttr);
					Packet_GetAttr(pRcvdPkt, PACKET_ATTR_ID_PORT, &PortAttr);
					if(!IPAttr || !PortAttr)
					{
						LOG_DEBUG("Traversal: incorrect packet format\n");
						break;
					}
					
					memcpy(&pTraversal->dwRemoteIP, IPAttr->Data, IPAttr->szData);
					memcpy(&pTraversal->wRemotePort, PortAttr->Data, PortAttr->szData);

					pTraversal->Status = STATUS_ATTEMPTING|CONNECT_READY;
					LOG_DEBUG("Traversal: STATUS_ATTEMPTING|CONNECT_READY\n");

					pTraversal->TimeOfLastEvent = NOW;
					break;
				}

				LOG_DEBUG("Traversal: incorrect status, cannot establish connection\n");
				break;

		default:
				LOG_DEBUG("Traversal: unknown msg type, ignoring\n");
				break;
	}

	return 1;
}


static int Traversal_Attempting(T_Traversal * pTraversal, TPacket ** pPktToCB)
{
	int i, MaxFD=0, Result;
	fd_set SelectFD;
	struct timeval TV;

	int SubStatus = pTraversal->Status & 0xE0;

	// LOG_TRACE()

	switch(SubStatus)
	{
		case CONNECT_READY:
				if(Time_GetRelativeTick(Time_GetTick(), pTraversal->TimeOfLastConnect) > (uint32)pTraversal->ReconnectDelay)
				{
					LOG_DEBUG("Traversal: beginning new connection attempts\n");

					//Flag = 0;
					for(i = 0; i < pTraversal->szConnectSocket; i++)
					{
						LOG_DEBUG("Traversal: connection attempt on port %d\n", ntohs(pTraversal->wRemotePort)+i);
						if(!Net_ConnectNonBlock(pTraversal->ConnectSocket[i], pTraversal->dwRemoteIP, htons(ntohs(pTraversal->wRemotePort)+i)))
						{
							LOG_DEBUG("Traversal: this connection attempt failed\n");
							pTraversal->SocketError |= (1<<i);
						}
					}

					pTraversal->TimeOfLastConnect = Time_GetTick();
					pTraversal->Status = STATUS_ATTEMPTING|CONNECT_GOING_ON;
					LOG_DEBUG("Traversal: STATUS_ATTEMPTING|CONNECT_GOING_ON\n");

					// compute after how much time you try another connect
					pTraversal->ReconnectDelay = pTraversal->ConnectDelay + (2000 * (float)rand() / (float)RAND_MAX);
					LOG_DEBUG("Traversal: ReconnectDelay: %d ms\n", pTraversal->ReconnectDelay);
				}

				break;


		case CONNECT_GOING_ON:
			{
				int Con;

				for(i = 0; i < pTraversal->szConnectSocket; i++)
				{
					// check for error condition
					if(pTraversal->SocketError & (1<<i))
					{
						//LOG_DEBUG("Traversal: not checking socket %d\n", pTraversal->ConnectSocket[i]);
						continue;
					}

					Con = Net_CheckNonBlockConnect(pTraversal->ConnectSocket[i]);
					switch(Con)
					{
						case -1:
								LOG_DEBUG("Traversal: Connect() failed (%d) on port %d\n", pTraversal->ConnectSocket[i], ntohs(pTraversal->wRemotePort)+i);
								pTraversal->SocketError |= (1<<i);
								break;

						case 0: // still in progress
								break;

						case 1:
							{
								LOG_DEBUG("Traversal: Connect() succeeded (%d) on port %d\n", pTraversal->ConnectSocket[i], ntohs(pTraversal->wRemotePort)+i);
								LOG_DEBUG("Traversal: STATUS_ESTABLISHED\n");

								pTraversal->Status = STATUS_ESTABLISHED;
								pTraversal->ConnectedSocket = pTraversal->ConnectSocket[i];
								pTraversal->ConnectSocket[i] = -1;

								//Comm_CreatePktType0(pPktToCB, PACKET_CONNECTION_SUCCESS);
								return 1;
							}

						default:
								LOG_DEBUG("NatTrav: error: Net_CheckNonBlockConnect()\n");
								return 0;
					}
				}

				// if current attempt has timed out, try again
				if(Time_GetRelativeTick(Time_GetTick(), pTraversal->TimeOfLastConnect) > (uint32)pTraversal->ReconnectDelay )
				{
					LOG_DEBUG("Traversal: connect timed out, make new one\n");

					// close and recreate connect sockets
#ifdef LINUX
					// for linux, we also need to close the listen socket
					if(!Traversal_CreateSockets(pTraversal, 3, pTraversal->szConnectSocket))
#else
					if(!Traversal_CreateSockets(pTraversal, 1, pTraversal->szConnectSocket))
#endif
					{
						LOG_DEBUG("NatTrav: error: Traversal_CreateSockets()\n");
						return 0;
					}

					pTraversal->Status = STATUS_ATTEMPTING|CONNECT_READY;
					LOG_DEBUG("Traversal: STATUS_ATTEMPTING|CONNECT_READY\n");
				}

				break;
			}


		default:
				LOG_DEBUG("Traversal: error: unexpected substatus: %d\n", pTraversal->Status & 0xE0);
				return 0;
	}
	
	
	// check if a connection was received
	FD_ZERO(&SelectFD);
	FD_SET(pTraversal->ListenSocket, &SelectFD);
	MaxFD = MAX(pTraversal->ListenSocket, MaxFD);

	TV.tv_sec = 0;
	TV.tv_usec = 0;

	Result = select(MaxFD+1, &SelectFD, NULL, NULL, &TV);

	if(Result<0)
	{
#ifdef LINUX
		if(Net_GetLastError()!=EINTR && Net_GetLastError()!=EAGAIN)
		{
			LOG_DEBUG("Traversal: error: select(): %s\n", strerror(Net_GetLastError()));
			return 0;
		}
#else
		if(Net_GetLastError()!=WSAEINTR)
		{
			LOG_DEBUG("Traversal: error: select(): %d\n", Net_GetLastError());
			return 0;
		}
#endif
	}

	if(FD_ISSET(pTraversal->ListenSocket, &SelectFD))
	{
		uint32 dwIP;
		uint16 wPort;

		if(!Net_Accept(pTraversal->ListenSocket, &pTraversal->ConnectedSocket, &dwIP, &wPort))
		{
			LOG_DEBUG("Traversal: error: Net_Accept()\n");
			return 0;
		}

		LOG_DEBUG("Traversal: connection received from %s:%d\n", INT_TO_IP(dwIP), ntohs(wPort));

		pTraversal->Status = STATUS_ESTABLISHED;
		LOG_DEBUG("Traversal: STATUS_ESTABLISHED\n");

		return 1;
	}

	// check if delay for NATTRAV expired
	if(NOW-pTraversal->TimeOfLastEvent > TO_ATTEMPTING)
	{
		pTraversal->TimeOfLastEvent = NOW;
		pTraversal->Status = STATUS_FAILED;
		LOG_DEBUG("Traversal: STATUS_FAILED\n");
	}

	return 1;
}


int Traversal_Loop(T_Traversal * pTraversal, TPacket ** pPktToCB)
{
	int Result;

	// LOG_TRACE();

	// update time
	NOW = time(NULL);


	// depending on the status, perform appropriate actions
	switch(pTraversal->Status & 0x1F) // takes 5 least significant bits
	{
		case STATUS_ATTEMPTING:
				Result = Traversal_Attempting(pTraversal, pPktToCB);
				break;

		case STATUS_WAITING:
				Result = 1;
				break;

		case STATUS_ESTABLISHED:
		case STATUS_FAILED:
				// we are not supposed to call this function in one of those states
		default:
				LOG_DEBUG("Traversal: unexpected status: %d\n", pTraversal->Status & 0x1F);
				Result = 0;
	}

	if(Result != 1)
	{
		return Result;
	}

	// Handle timeouts
	switch(pTraversal->Status)
	{
		case STATUS_WAITING:
				if(NOW-pTraversal->TimeOfLastEvent > TO_WAITING)
				{
					LOG_DEBUG("Traversal: error: CB is not responding\n");
					return 0;
				}
				break;

		default:
				break;
	}

	return 1;
}


int Traversal_Close(T_Traversal * pTraversal)
{
	int i;

	LOG_TRACE();

	if(!pTraversal)
		return 0;

	// close sockets
	for(i = 0; i < pTraversal->szConnectSocket; i++)
		Net_CloseSocket(&pTraversal->ConnectSocket[i]);
	Net_CloseSocket(&pTraversal->ListenSocket);
	Net_CloseSocket(&pTraversal->ConnectedSocket);

	if(pTraversal->ConnectSocket)
		free(pTraversal->ConnectSocket);

	free(pTraversal);

	return 1;
}



