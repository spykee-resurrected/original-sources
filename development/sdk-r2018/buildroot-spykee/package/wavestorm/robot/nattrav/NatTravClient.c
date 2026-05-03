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
#include <Traversal.h>
#include <NetHelpers.h>
#include <Log.h>
#include <Types.h>
#include <Macros.h>
#include <Strings.h>


// status
#define BEGIN              0
#define TARGET_PHASE       1
#define WAITING_PHASE      2
#define PORT_FWD_PHASE     3
#define TRAVERSAL_PHASE    4
#define TEST_PHASE         5
#define SUCCESS            6
#define FAILURE            7


// modules status
#define STATUS_TARGET_OPEN         0
#define STATUS_TARGET_DONE         4
#define STATUS_PORTFWD_OPEN        0
#define STATUS_PORTFWD_SUCCESS     3
#define STATUS_TRAVERSAL_OPEN      0
#define STATUS_TRAVERSAL_SUCCESS   4
#define STATUS_TRAVERSAL_FAILURE   8


#define CONNECT_RATE   250



static int * GetPortList(char *PortList, int * nPorts)
{
	char **PortListArray = NULL, **Tmp = NULL;
	int i, j, k, beg, end, index, szPortArray, nResult, nResultTmp;
	int *PortArray;

	PortListArray = String_Split(PortList, ',', &nResult);
	szPortArray = nResult;
	PortArray = malloc(szPortArray * sizeof(int));
	memset(PortArray, 0, szPortArray * sizeof(int));

	index = 0;
	for(i = 0; i < nResult; i++)
	{
		if(String_IsNumber(PortListArray[i]))
		{
			PortArray[index] = atoi(PortListArray[i]);
			index++;
		}

		else //port range
		{
			Tmp = String_Split(PortListArray[i], '-', &nResultTmp);
			if(nResultTmp != 2)
			{
				LOG_DEBUG("Incorrect format for list of ports\n");
				
				// free Tmp and PortListArray
				for(k = 0; k < nResultTmp; k++)
				{
					if(Tmp[k])
						free(Tmp[k]);
				} 
				free(Tmp);
				for(k = 0; k < nResult; k++)
				{
					if(PortListArray[k]) 
					free(PortListArray[k]);
				}
				free(PortListArray);
				
				return 0;
			}

			if(!String_IsNumber(Tmp[0]) || !String_IsNumber(Tmp[1]))
			{
				LOG_DEBUG("Incorrect formating of list of ports\n");
				
				// free Tmp and PortListArray
				for(k = 0; k < nResultTmp; k++)
				{
					if(Tmp[k])
						free(Tmp[k]);
				}
				free(Tmp);
				for(k = 0; k < nResult; k++)
				{
					if(PortListArray[k])
						free(PortListArray[k]);
				}
				free(PortListArray);
				
				return 0;
			}

			end = atoi(Tmp[1]);
			beg = atoi(Tmp[0]);
			if(end <= beg || end - beg > 100)
			{
				LOG_DEBUG("Incorrect format for port range or range too large\n");
				
				// free Tmp and PortListArray
				for(k = 0; k < nResultTmp; k++)
				{
					if(Tmp[k])
						free(Tmp[k]);
				} 
				free(Tmp);
				for(k = 0; k < nResult; k++)
				{
					if(PortListArray[k])
						free(PortListArray[k]);
				}
				free(PortListArray);
				
				return 0;
			}

			PortArray = realloc(PortArray, (szPortArray+end-beg) * sizeof(int));
			szPortArray += end-beg;
			for(j = beg; j <= end; j++)
			{
				PortArray[index] = j;
				index++;
			}
			
			// free Tmp and PortListArray
			for(k = 0; k < nResultTmp; k++)
			{
				if(Tmp[k])
					free(Tmp[k]);
			}
			free(Tmp);
		}
	}
	
	for(k = 0; k < nResult; k++)
	{
		if(PortListArray[k])
			free(PortListArray[k]);
	}
	free(PortListArray);

	*nPorts = szPortArray;
	return PortArray;
}


static int NatTravClient_CloseHandles(T_NatTravClient * pNatTravClient)
{
	LOG_TRACE();

	if(!pNatTravClient)
		return 0;

	if(pNatTravClient->pTarget)
	{
		Target_Close(pNatTravClient->pTarget);
		pNatTravClient->pTarget = NULL;
	}
	if(pNatTravClient->pPortFwd)
	{
		PortForwarding_Close(pNatTravClient->pPortFwd);
		pNatTravClient->pPortFwd = NULL;
	}
	if(pNatTravClient->pTraversal)
	{
		Traversal_Close(pNatTravClient->pTraversal);
		pNatTravClient->pTraversal = NULL;
	}

	return 1;
}


static int NatTravClient_ReceiveCBMsg(T_NatTravClient * pNatTravClient)
{
	int r, MaxFD=0, Result;
	fd_set SelectFD;
	struct timeval TV;
	TPacket * pRcvdPkt;

	//LOG_TRACE();

	// Handle msgs from CB
	MaxFD = 0;
	FD_ZERO(&SelectFD);
	FD_SET(pNatTravClient->CBSocket, &SelectFD);
	MaxFD = MAX(pNatTravClient->CBSocket, MaxFD);

	TV.tv_sec = 0;
	TV.tv_usec = 0;
	
	Result = select(MaxFD+1, &SelectFD, NULL, NULL, &TV);
	
	if(Result < 0)
	{
#ifdef LINUX
		if(Net_GetLastError()!=EINTR && Net_GetLastError()!=EAGAIN)
		{
			LOG_DEBUG("error: select(): %d\n", Net_GetLastError());
			return 0;
		}
#else
		if(Net_GetLastError()!=WSAEINTR)
		{
			LOG_DEBUG("error: select(): %d\n", Net_GetLastError());
			return 0;
		}
#endif

		pRcvdPkt = NULL;
	}
	
	else if(Result == 0)
	{
		// nothing to do
	}
	
	else if(Result > 0)
	{
		// receive message
		if(!Comm_RecvFromTCPSocket(pNatTravClient->CBSocket, &pRcvdPkt))
		{
			LOG_DEBUG("error: Comm_RecvFromTCPSocket(): CB connection closed\n");
			return 0;
		}
		
		// intercept INIT msgs, otherwise, let modules process messages
		switch(pRcvdPkt->Type)
		{
			case PACKET_INIT_PORT_FWD:
				pNatTravClient->pPortFwd = PortForwarding_Open();
				pNatTravClient->Status = PORT_FWD_PHASE;
				break;
				
			case PACKET_INIT_TRAVERSAL:
				pNatTravClient->pTraversal = Traversal_Open();
				pNatTravClient->Status = TRAVERSAL_PHASE;
				break;
				
			case PACKET_CONNECTION_FAILED:
				LOG_DEBUG("NTC: Connection attempt failed, exiting\n");
				pNatTravClient->Status = FAILURE;
				r = 0;
				break;				
				
			default:
			{
				TPacket * pPktToCB = NULL;
				
				// Handle msg in module
				// Do NOT return within the switch statement (memory leak)
				switch(pNatTravClient->Status)
				{
					case TARGET_PHASE:
						// to do
						r = 1;
						break;
					
					case PORT_FWD_PHASE:
						// pPktToCB is sent after the switch statement
						r = PortForwarding_RecvCBMsg(pNatTravClient->pPortFwd, pRcvdPkt, &pPktToCB);
						break;
					
					case TRAVERSAL_PHASE:
						// pPktToCB is sent after the switch statement
						r = Traversal_RecvCBMsg(pNatTravClient->pTraversal, pRcvdPkt, &pPktToCB);
						break;
						
					default:
						LOG_DEBUG("error: unhandled status: %d\n", pNatTravClient->Status);
						r = 0;
				}
				
				if(r < 1)
				{
					Packet_Destroy(pPktToCB);
					LOG_DEBUG("error: r < 0\n");
					return 0;
				}
				
				// send pkt to CB if needed
				if(pPktToCB)
				{
					if(!Comm_SendPacketTo(pNatTravClient->CBSocket, pPktToCB, 0, 0))
					{
						Packet_Destroy(pPktToCB);
						LOG_DEBUG("error: Comm_SendPacketTo()\n");
						return 0;
					}
					// pPktToCB is freed in Comm_SendPacketTo()
				}
			}
		}
		
		// deallocate pRcvdPkt
		Packet_Destroy(pRcvdPkt);
	}

	return 1;
}


static int NatTravClient_InitTestConnection(T_NatTravClient * pNatTravClient, int Socket)
{
	LOG_TRACE();
	
	if(!Comm_SendMsgType0(Socket, PACKET_CONNECTION_TEST, 0, 0))
		return 0;
	
	pNatTravClient->Status = TEST_PHASE;
	pNatTravClient->ConnectedSocket = Socket;
	return 1;
}


static int NatTravClient_TestConnection(T_NatTravClient * pNatTravClient)
{
	int MaxFD=0, Result;
	fd_set SelectFD;
	struct timeval TV;
	TPacket * pRcvdPkt = NULL;

	LOG_TRACE();

	// Check if a message has been received
	MaxFD = 0;
	FD_ZERO(&SelectFD);
	FD_SET(pNatTravClient->ConnectedSocket, &SelectFD);
	MaxFD = MAX(pNatTravClient->ConnectedSocket, MaxFD);

	TV.tv_sec = 0;
	TV.tv_usec = 0;

	Result = select(MaxFD+1, &SelectFD, NULL, NULL, &TV);

	if(Result < 0)
	{
#ifdef LINUX
		if(Net_GetLastError()!=EINTR && Net_GetLastError()!=EAGAIN)
		{
			LOG_DEBUG("error: select(): %d\n", Net_GetLastError());
			return 0;
		}
#else
		if(Net_GetLastError()!=WSAEINTR)
		{
			LOG_DEBUG("error: select(): %d\n", Net_GetLastError());
			return 0;
		}
#endif
	}

	else if(Result>0)
	{
		// receive message
		if(!Comm_RecvFromTCPSocket(pNatTravClient->ConnectedSocket, &pRcvdPkt))
		{
			LOG_DEBUG("error: Comm_RecvFromTCPSocket(): test socket closed\n");
			return 0;
		}
		
		if(pRcvdPkt->Type != PACKET_CONNECTION_TEST)
		{
			Packet_Destroy(pRcvdPkt);
			LOG_DEBUG("NTC: Incorrect packet type received for test\n");
			return 0;
		}
		
		Packet_Destroy(pRcvdPkt);
		LOG_DEBUG("NTC: Test successful\n");
		
		if(!Comm_SendMsgType0(pNatTravClient->CBSocket, PACKET_CONNECTION_SUCCESS, 0, 0))
		{
			return 0;
		}
		
		pNatTravClient->Status = SUCCESS;
	}
	
	return 1;
}


static int NatTravClient_Begin(T_NatTravClient * pNatTravClient, int * Error, int * Socket)
{
	LOG_TRACE();

	// detect missing parameters
	if(pNatTravClient->Type == TYPE_NONE)
	{
		LOG_DEBUG("error: parameter 'type' has not been defined\n");
		*Error = ERROR_MISSING_INFO;
		return 0;
	}

	if(strlen(pNatTravClient->CBHostName) == 0)
	{
		LOG_DEBUG("error: parameter 'servername' has not been defined\n");
		*Error = ERROR_MISSING_INFO;
		return 0;
	}

	if(pNatTravClient->TCPPort == 0)
	{
		LOG_DEBUG("error: parameter 'tcpport' has not been defined\n");
		*Error = ERROR_MISSING_INFO;
		return 0;
	}

	if(pNatTravClient->Login == NULL)
	{
		LOG_DEBUG("error: parameter 'targetlogin' has not been defined\n");
		*Error = ERROR_MISSING_INFO;
		return 0;
	}
	
	if(pNatTravClient->Service == NULL)
	{
		LOG_DEBUG("error: parameter 'service' has not been defined\n");
		*Error = ERROR_MISSING_INFO;
		return 0;
	}
	
	if(pNatTravClient->Domain == NULL)
	{
		LOG_DEBUG("error: parameter 'domain' has not been defined\n");
		*Error = ERROR_MISSING_INFO;
		return 0;
	}

	if(pNatTravClient->Type == TYPE_TARGET)
	{
		if(pNatTravClient->Password == NULL)
		{
			LOG_DEBUG("error: parameter 'targetpassword' has not been defined\n");
			*Error = ERROR_MISSING_INFO;
			return 0;
		}

		if(pNatTravClient->UDPPort == 0)
		{
			LOG_DEBUG("error: parameter 'udpport' has not been defined\n");
			*Error = ERROR_MISSING_INFO;
			return 0;
		}
	}

	// for network
	Net_Init();

	// init target
	pNatTravClient->pTarget = Target_Open();
	pNatTravClient->Status = TARGET_PHASE;

	return 1;
}


static int NatTravClient_RunTarget(T_NatTravClient * pNatTravClient, int * Error, int * Socket)
{
	// LOG_TRACE();

	// if target has not been allocated
	if(pNatTravClient->pTarget == NULL)
	{
		*Error = ERROR_TARGET;
		return 0;
	}

	switch(pNatTravClient->pTarget->Status)
	{
		case STATUS_TARGET_OPEN:
			if(!Target_Setup(pNatTravClient->pTarget, pNatTravClient->Type, pNatTravClient->Login, pNatTravClient->Service, pNatTravClient->Domain, pNatTravClient->Password, pNatTravClient->CBHostName, pNatTravClient->TCPPort, pNatTravClient->UDPPort, Error))
			{
				*Error = ERROR_TARGET;
				return 0;
			}
			break;

		case STATUS_TARGET_DONE:
			LOG_DEBUG("NTC: STATUS_TARGET_DONE\n");
			pNatTravClient->CBSocket = pNatTravClient->pTarget->TCPSocket;
			pNatTravClient->pTarget->TCPSocket = -1;
			if(!Target_Close(pNatTravClient->pTarget))
			{
				*Error = ERROR_TARGET;
				return 0;
			}
			pNatTravClient->pTarget = NULL;
			
			pNatTravClient->Status = WAITING_PHASE;
			break;

		default:
			if(!Target_Loop(pNatTravClient->pTarget, Error))
			{
				return 0;
			}
			break;
	}

	return 1;
}


static int NatTravClient_RunTraversal(T_NatTravClient * pNatTravClient)
{
	TPacket * pPktToCB = NULL;

	//LOG_TRACE();

	// if target has not been allocated
	if(pNatTravClient->pTraversal == NULL)
	{
		return 0;
	}

	switch(pNatTravClient->pTraversal->Status)
	{
		case STATUS_TRAVERSAL_OPEN:
			if(!Net_GetSockName(pNatTravClient->CBSocket, &pNatTravClient->dwLocalIP, &pNatTravClient->wLocalPort))
			{
				return 0;
			}

			//if(!Traversal_Setup(pNatTravClient->pTraversal, pNatTravClient->dwLocalIP, pNatTravClient->wLocalPort, 3, CONNECT_RATE, &pPktToCB))
			if(!Traversal_Setup(pNatTravClient->pTraversal, pNatTravClient->dwLocalIP, pNatTravClient->wLocalPort, 1, CONNECT_RATE, &pPktToCB))
			{
				return 0;
			}
			break;
		
		case STATUS_TRAVERSAL_SUCCESS:
			if(NatTravClient_InitTestConnection(pNatTravClient, pNatTravClient->pTraversal->ConnectedSocket))
			{
				pNatTravClient->pTraversal->ConnectedSocket = -1;		// so that socket is not closed later on
				break;
			}
			// continue to STATUS_TRAVERSAL_FAILURE
		
		case STATUS_TRAVERSAL_FAILURE:
			if(!Comm_SendMsgType0(pNatTravClient->CBSocket, PACKET_CONNECTION_FAILED, 0, 0))
				return 0;
			pNatTravClient->Status = WAITING_PHASE;
			break;

		default:
			if(!Traversal_Loop(pNatTravClient->pTraversal, &pPktToCB))
			{
				return 0;
			}
			break;
	}
			
	// send pkt to CB if needed
	if(pPktToCB)
	{
		if(!Comm_SendPacketTo(pNatTravClient->CBSocket, pPktToCB, 0, 0))
		{
			Packet_Destroy(pPktToCB);
			return 0;
		}
		// pPktToCB is freed in Comm_SendPacketTo()
	}

	return 1;
}


static int NatTravClient_RunPortForwarding(T_NatTravClient * pNatTravClient)
{
	TPacket * pPktToCB = NULL;

	//LOG_TRACE();

	// if target has not been allocated
	if(pNatTravClient->pPortFwd == NULL)
	{
		return 0;
	}

	switch(pNatTravClient->pPortFwd->Status)
	{
		case STATUS_PORTFWD_OPEN:
			if(!PortForwarding_Setup(pNatTravClient->pPortFwd, pNatTravClient->NATFwdPort, pNatTravClient->LocalFwdPort))
			{
				return 0;
			}
			break;
			
		case STATUS_PORTFWD_SUCCESS:
			if(NatTravClient_InitTestConnection(pNatTravClient, pNatTravClient->pPortFwd->ConnSocket))
			{
				pNatTravClient->pPortFwd->ConnSocket = -1;		// so that socket is not closed later on
				break;
			}
		
		default:
				if(!PortForwarding_Loop(pNatTravClient->pPortFwd, &pPktToCB))
				{
					return 0;
				}

				// send pkt to CB if needed
				if(pPktToCB)
				{
					if(!Comm_SendPacketTo(pNatTravClient->CBSocket, pPktToCB, 0, 0))
					{
						Packet_Destroy(pPktToCB);
						return 0;
					}
					// pPktToCB is freed in Comm_SendPacketTo()
				}
				break;
	}

	return 1;
}


T_NatTravClient * NatTravClient_Open()
{
	T_NatTravClient * pNatTravClient;

	pNatTravClient = malloc(sizeof(T_NatTravClient));
	memset(pNatTravClient, 0, sizeof(T_NatTravClient));
	pNatTravClient->CBSocket = -1;
	pNatTravClient->ConnectedSocket = -1;

	return pNatTravClient;
}


int NatTravClient_SetParameter(T_NatTravClient * pNatTravClient, char * Name, char * Value, int * Error)
{
	if(Name == NULL || Value == NULL)
	{
		*Error = ERROR_PARAMETER;
		return 0;
	}


	if(strncmp(Name, "type", strlen("type")) == 0)
	{
		if(strncmp(Value, "target", strlen("target")) == 0)
		{
			pNatTravClient->Type = TYPE_TARGET;
			return 1;
		}
		if(strncmp(Value, "initiator", strlen("initiator")) == 0)
		{
			pNatTravClient->Type = TYPE_INITIATOR;
			return 1;
		}
		LOG_DEBUG("NatTravClient: value '%s' is incorrect for parameter '%s'\n", Value, Name);
		*Error = ERROR_PARAMETER;
		return 0;
	}


	if(strncmp(Name, "servername", strlen("servername")) == 0)
	{
		pNatTravClient->CBHostName = String_Duplicate(Value, strlen(Value));
		return 1;
	}
	
	
	if(strncmp(Name, "tcpport", strlen("tcpport")) == 0)
	{
		pNatTravClient->TCPPort = atoi(Value);
		if(pNatTravClient->TCPPort <= 0 || pNatTravClient->TCPPort > 65535)
		{
			LOG_DEBUG("NatTravClient: value '%s' is incorrect for a port\n", Value);
			*Error = ERROR_PARAMETER;
			return 0;
		}
		LOG_DEBUG("NatTravClient: TCP port: %d\n", pNatTravClient->TCPPort);
		return 1;
	}
	
	if(strncmp(Name, "udpport", strlen("udpport")) == 0)
	{
		pNatTravClient->UDPPort = atoi(Value);
		if(pNatTravClient->UDPPort <= 0 || pNatTravClient->UDPPort > 65535)
		{
			LOG_DEBUG("NatTravClient: value '%s' is incorrect for a port\n", Value);
			*Error = ERROR_PARAMETER;
			return 0;
		}
		LOG_DEBUG("NatTravClient: UDP port: %d\n", pNatTravClient->UDPPort);
		return 1;
	}

/*
	if(strncmp(Name, "tcpports", strlen("tcpports")) == 0)
	{
		pNatTravClient->TCPPorts = GetPortList(Value, &pNatTravClient->nTCPPorts);
		for(i = 0; i < pNatTravClient->nTCPPorts; i++)
		{
			if(pNatTravClient->TCPPorts[i] <= 0 || pNatTravClient->TCPPorts[i] > 65535)
			{
				LOG_DEBUG("NatTravClient: value '%d' is incorrect for a port\n", pNatTravClient->TCPPorts[i]);
				*Error = ERROR_PARAMETER;
				return 0;
			}
		}
		LOG_DEBUG("NatTravClient: %d TCP ports:\n", pNatTravClient->nTCPPorts);
		for(i = 0; i < pNatTravClient->nTCPPorts; i++)
		{
			LOG_DEBUG("%d\n", pNatTravClient->TCPPorts[i]);
		}
		return 1;
	}


	if(strncmp(Name, "udpport", strlen("udpport")) == 0)
	{
		pNatTravClient->UDPPorts = GetPortList(Value, &pNatTravClient->nUDPPorts);
		for(i = 0; i < pNatTravClient->nUDPPorts; i++)
		{
			if(pNatTravClient->UDPPorts[i] <= 0 || pNatTravClient->UDPPorts[i] > 65535)
			{
				LOG_DEBUG("NatTravClient: value '%d' is incorrect for a port\n", pNatTravClient->UDPPorts[i]);
				*Error = ERROR_PARAMETER;
				return 0;
			}
		}
		LOG_DEBUG("NatTravClient: %d UDP ports:\n", pNatTravClient->nUDPPorts);
		for(i = 0; i < pNatTravClient->nUDPPorts; i++)
		{
			LOG_DEBUG("%d\n", pNatTravClient->UDPPorts[i]);
		}
		return 1;
	}
*/

	if(strncmp(Name, "targetlogin", strlen("targetlogin")) == 0)
	{
		pNatTravClient->Login = String_Duplicate(Value, strlen(Value));
		return 1;
	}


	if(strncmp(Name, "targetpassword", strlen("targetpassword")) == 0)
	{
		pNatTravClient->Password = String_Duplicate(Value, strlen(Value));
		return 1;
	}
	
	
	if(strncmp(Name, "service", strlen("service")) == 0)
	{
		pNatTravClient->Service = String_Duplicate(Value, strlen(Value));
		return 1;
	}


	if(strncmp(Name, "domain", strlen("domain")) == 0)
	{
		pNatTravClient->Domain = String_Duplicate(Value, strlen(Value));
		return 1;
	}


	/* for port forwarding, you must pass two ports:
			port1 : external port (port which is forwarded by the router)
			port2 : local listen port
	*/
	if(strncmp(Name, "portforwarding", strlen("portforwarding")) == 0)
	{
		int nPorts;
		int * FwdPorts;

		FwdPorts = GetPortList(Value, &nPorts);
		if(nPorts != 2)
		{
			LOG_DEBUG("NatTravClient: value '%s' is incorrect for port forwarding\n", Value);
			*Error = ERROR_PARAMETER;
			if(FwdPorts)
				free(FwdPorts);
			return 0;
		}
		if(FwdPorts[0] <= 0 || FwdPorts[0] > 65535 || FwdPorts[1] <= 0 || FwdPorts[1] > 65535)
		{
			LOG_DEBUG("NatTravClient: one port is < 0 or > 65535 in portforwarding parameter\n");
			*Error = ERROR_PARAMETER;
			if(FwdPorts)
				free(FwdPorts);
			return 0;
		}

		pNatTravClient->NATFwdPort = FwdPorts[0];
		pNatTravClient->LocalFwdPort = FwdPorts[1];
		if(FwdPorts)
				free(FwdPorts);

		return 1;
	}

	LOG_DEBUG("NatTravClient: unknown parameter '%s'\n", Name);
	*Error = ERROR_PARAMETER;
	return 0;
}


int NatTravClient_Loop(T_NatTravClient * pNatTravClient, int * Error, int * Socket)
{
	//LOG_TRACE();

	// inits
	*Error = ERROR_NONE;
	*Socket = -1;

	switch(pNatTravClient->Status)
	{
		case BEGIN:
			if(!NatTravClient_Begin(pNatTravClient, Error, Socket))
			{
				return 0;
			}
			break;

		case TARGET_PHASE:
			if(!NatTravClient_RunTarget(pNatTravClient, Error, Socket))
				return 0;
			break;
		
		case WAITING_PHASE:
			// wait for msg from CB
			break;

		case PORT_FWD_PHASE:
			if(!NatTravClient_RunPortForwarding(pNatTravClient))
			{
				*Error = ERROR_PORT_FWD;
				return 0;
			}
			break;
		
		case TRAVERSAL_PHASE:
			if(!NatTravClient_RunTraversal(pNatTravClient))
			{
				*Error = ERROR_TRAVERSAL;
				return 0;
			}
			break;
		
		case TEST_PHASE:
			if(!NatTravClient_TestConnection(pNatTravClient))
			{
				if(!Comm_SendMsgType0(pNatTravClient->CBSocket, PACKET_CONNECTION_FAILED, 0, 0))
				{
					*Error = ERROR_COMM;
					return 0;
				}
				
				pNatTravClient->ConnectedSocket = -1;
				pNatTravClient->Status = WAITING_PHASE;
			}
			
			if(pNatTravClient->Status == SUCCESS)
			{
				*Socket = pNatTravClient->ConnectedSocket;
				NatTravClient_CloseHandles(pNatTravClient);
				return 1;
			}
			break;
			
		case FAILURE:
			*Error = ERROR_FAILURE;
			return 0;
			
		default:
				LOG_DEBUG("error: unknown status: %d\n", pNatTravClient->Status);
				break;
	}
	
	// Check if messages have been received from CB (if connected)
	if(pNatTravClient->CBSocket > -1)
	{
		if(!NatTravClient_ReceiveCBMsg(pNatTravClient))
		{
			// in case of success, it is expected that CB closes the connection
			if(pNatTravClient->Status == SUCCESS)
				return 1;
			
			if(pNatTravClient->Status == TEST_PHASE)
				return 1;
			
			LOG_DEBUG("error: NatTravClient_ReceiveCBMsg(): %d\n", (int)pNatTravClient->Status);
			*Error = ERROR_COMM;
			return 0;
		}
	}

	return 1;
}


int NatTravClient_Close(T_NatTravClient * pNatTravClient)
{
	LOG_TRACE();

	if(!pNatTravClient)
		return 0;

	// close handles
	NatTravClient_CloseHandles(pNatTravClient);

	// variables
	if(pNatTravClient->Login)
		free(pNatTravClient->Login);
	if(pNatTravClient->Password)
		free(pNatTravClient->Password);
	if(pNatTravClient->Service)
		free(pNatTravClient->Service);
	if(pNatTravClient->Domain)
		free(pNatTravClient->Domain);
	if(pNatTravClient->CBHostName)
		free(pNatTravClient->CBHostName);
	
	free(pNatTravClient);

	return 1;
}


