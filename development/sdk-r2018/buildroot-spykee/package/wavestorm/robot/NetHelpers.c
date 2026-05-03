#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(LINUX) || defined(APPLE)
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/tcp.h>
#endif

#ifdef WIN32
#define _WIN32_WINNT	0x0501
//#define FD_SETSIZE		1024	// update fd_set size
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#include <NetHelpers.h>
#include <Strings.h>
#include <Log.h>

#ifndef MAX
#define MAX(u,v)	((u)>(v)?(u):(v))
#endif

#define LISTEN_BACKLOG	8	/* default on BSD-derived systems: 5 */


void Net_Init(void)
{
#ifdef WIN32
	WSADATA Wsadata;
	
	WSAStartup(MAKEWORD(2,2), &Wsadata);
#endif
}


void Net_Cleanup(void)
{
#ifdef WIN32
	WSACleanup();
#endif
}


char *Net_GetLastErrorString(uint32 ErrorID, char *TmpBuf, int szTmpBuf)
{
#if defined(LINUX) || defined(APPLE)
	char String[256];
	int lCopy;
	
	String[0] = 0;
	strerror_r((int)ErrorID, String, sizeof(String) - 1);
	lCopy = strlen(String);
	if(lCopy >= szTmpBuf)
		lCopy = szTmpBuf - 1;
	memcpy(TmpBuf, String, lCopy);
	TmpBuf[lCopy] = 0;
#else
	char String[256];
	int lCopy;
	
	String[0] = 0;
	FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM, NULL, ErrorID, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPTSTR)&String, sizeof(String) - 1, NULL);
	lCopy = String_Trim(String, 0);
	if(lCopy >= szTmpBuf)
		lCopy = szTmpBuf - 1;
	memcpy(TmpBuf, String, lCopy);
	TmpBuf[lCopy] = 0;
#endif
	
	return TmpBuf;
}


//	fixme: strerror(errno)
char *Net_DwordToIP(uint32 dwIP, char *TmpBuf)
{
	struct in_addr Addr;
	
	Addr.s_addr = dwIP;
	TmpBuf[0] = 0;
	strcpy(TmpBuf, inet_ntoa(Addr));
	
	return TmpBuf;
}


char *Net_AddrToString(uint32 dwIP, uint16 wPort, char *TmpBuf)
{
	struct in_addr Addr;
	
	Addr.s_addr = dwIP;
	TmpBuf[0] = 0;
	sprintf(TmpBuf, "%s:%d", inet_ntoa(Addr), Net_ToHost16(wPort));
	
	return TmpBuf;
}


void Net_StringToAddr(char *Host, uint32 *pdwIP, uint16 *pwPort)
{
	char Hostname[256];
	int iPos, Port;
	uint32 dwIP = 0;
	
	
	iPos = String_IndexOf(Host, ':');
	if(iPos > 0)
	{
		snprintf(Hostname, sizeof(Hostname), "%.*s", iPos, Host);
		Port = atoi(&Host[iPos + 1]);
	}
	else
	{
		snprintf(Hostname, sizeof(Hostname), "%s", Host);
		Port = 0;
	}
	Net_GetHostIP(Hostname, &dwIP);
	
	if(pdwIP)
		*pdwIP = dwIP;
	if(pwPort)
		*pwPort = Net_ToNet16(Port);
}


int Net_IPToDword(char *IP, uint32 *pdwIP)
{
	if(!IP || !pdwIP)
		return 0;
	
#ifdef WIN32
	{
		uint32 dwIP = 0;
		
		if(strcmp(IP, "255.255.255.255") == 0
		|| strcmp(IP, "0377.0377.0377.0377") == 0
		|| strcmp(IP, "0xff.0xff.0xff.0xff") == 0
		|| strcmp(IP, "0Xff.0Xff.0Xff.0Xff") == 0)
		{
			*pdwIP = (uint32)-1;
			return 1;
		}
		
		dwIP = inet_addr(IP);
		if(dwIP == ((uint32)-1))
			return 0;
		
		*pdwIP = dwIP;
		return 1;
	}
#else
	{
		struct in_addr Addr;
		if(!inet_aton(IP, &Addr))
			return 0;
		
		*pdwIP = Addr.s_addr;
		return 1;
	}
#endif
	
	return 0;
}


int Net_SetOptionBlock(int Socket, int Enable)
{
#ifdef WIN32
	u_long ioctl_arg = (Enable == 0);
	ioctlsocket(Socket, FIONBIO, (u_long*)&ioctl_arg);
#endif
	
#if defined(LINUX) || defined(APPLE)
	int Flags = fcntl(Socket, F_GETFL);
	if(Flags < 0)
	{
		LOG_DEBUG("error: fcntl(F_GETFL): %d\n", Net_GetLastError());
		return 0;
	}
	
	if(!Enable)
		Flags |= O_NONBLOCK;
	else
		Flags &= ~O_NONBLOCK;
	
	if(fcntl(Socket, F_SETFL, Flags) < 0)
	{
		LOG_DEBUG("error: fcntl(F_SETFL): %d\n", Net_GetLastError());
		return 0;
	}
#endif
	return 1;
}


int Net_SetOptionTimeout(int Socket, int RecvTimeout, int SendTimeout)
{
	if(RecvTimeout > 0)
	{
#if defined(LINUX) || defined(APPLE)
		struct timeval TV;
		
		TV.tv_sec = RecvTimeout / 1000;
		TV.tv_usec = (RecvTimeout % 1000) * 1000;
		
		if(setsockopt(Socket, SOL_SOCKET, SO_RCVTIMEO, (void*)&TV, sizeof(TV)) < 0)
			return 0;
#else
		if(setsockopt(Socket, SOL_SOCKET, SO_RCVTIMEO, (void*)&RecvTimeout, sizeof(RecvTimeout)) < 0)
			return 0;
#endif
	}
	
	if(SendTimeout > 0)
	{
#if defined(LINUX) || defined(APPLE)
		struct timeval TV;
		
		TV.tv_sec = SendTimeout / 1000;
		TV.tv_usec = (SendTimeout % 1000) * 1000;
		
		if(setsockopt(Socket, SOL_SOCKET, SO_SNDTIMEO, (void*)&TV, sizeof(TV)) < 0)
			return 0;
#else
		if(setsockopt(Socket, SOL_SOCKET, SO_RCVTIMEO, (void*)&SendTimeout, sizeof(SendTimeout)) < 0)
			return 0;
#endif
	}
	
	return 1;
}


int Net_SetOptionBroadcast(int Socket, int Enable)
{
	if(setsockopt(Socket, SOL_SOCKET, SO_BROADCAST, (void*)&Enable, sizeof(Enable)) < 0)
		return 0;
	return 1;
}


int Net_SetOptionKeepAlive(int Socket, int Enable)
{
	if(setsockopt(Socket, SOL_SOCKET, SO_KEEPALIVE, (void*)&Enable, sizeof(Enable)) < 0)
		return 0;
	return 1;
}


int Net_SetOptionTcpNoDelay(int Socket, int Enable)
{
	if(setsockopt(Socket, IPPROTO_TCP, TCP_NODELAY, (void*)&Enable, sizeof(Enable)) < 0)
		return 0;
	return 1;
}


int Net_SetOptionMulticastTTL(int Socket, int TTL)
{
	if(setsockopt(Socket, IPPROTO_IP, IP_MULTICAST_TTL, (void*)&TTL, sizeof(TTL)) < 0)
		return 0;
	return 1;
}


int Net_SetOptionMulticastIF(int Socket, uint32 dwIP)
{
	if(setsockopt(Socket, IPPROTO_IP, IP_MULTICAST_IF, (void*)&dwIP, sizeof(dwIP)) < 0)
		return 0;
	return 1;
}


int Net_SetOptionMulticastMembership(int Socket, uint32 dwIFaceIP, uint32 dwMulticastIP)
{
	struct ip_mreq McastAddr;
	
	memset(&McastAddr, 0, sizeof(struct ip_mreq));
	McastAddr.imr_interface.s_addr = dwIFaceIP;
	McastAddr.imr_multiaddr.s_addr = dwMulticastIP;
	
	if(setsockopt(Socket, IPPROTO_IP, IP_ADD_MEMBERSHIP, (void*)&McastAddr, sizeof(struct ip_mreq)) < 0)
		return 0;
	
	return 1;
}


#ifdef WIN32

#undef FD_ZERO2
#define FD_ZERO2(set)\
do\
{\
	((TFDSet*)(set))->Count = 0;\
	/*memset(((TFDSet*)(set))->Bitmask, 0, FDSET_SIZE / sizeof(uint8));*/\
}while(0)

#undef FD_ISSET2
#define FD_ISSET2(fd, set) __WSAFDIsSet((SOCKET)(fd), (fd_set*)(set))

#undef FD_SET2
#define FD_SET2(fd, set)\
do\
{\
	uint32 i;\
	for(i=0;i<((fd_set*)(set))->fd_count;i++)\
	{\
		if(((fd_set*)(set))->fd_array[i] == (fd))\
		{\
			break;\
		}\
	}\
	if(i >= ((fd_set*)(set))->fd_count)\
	{\
		if(((fd_set*)(set))->fd_count < FDSET_SIZE)\
		{\
			((fd_set*)(set))->fd_array[i] = (fd);\
			((fd_set*)(set))->fd_count++;\
		}\
	}\
}while(0)

#else

#undef FD_ZERO2
#define FD_ZERO2(set) FD_ZERO(set)

#undef FD_ISSET2
#define FD_ISSET2(fd, set) FD_ISSET(fd, set)

#undef FD_SET2
#define FD_SET2(fd, set) FD_SET(fd, set)

#endif


void Net_Select_Reset(TNetSelect *NetSelect)
{
	//LOG_TRACE();
	
	if(!NetSelect)
		return;
	
	memset(NetSelect, 0, sizeof(TNetSelect));
}


void Net_Select_Add(TNetSelect *NetSelect, int FD, uint8 OpFlag)
{
	TNetSelectFD *pFD;
	
	
	//LOG_TRACE();
	
	if(!NetSelect || FD < 0 || OpFlag == NET_OP_NONE)
		return;
	
	if(NetSelect->lFD >= FDSET_SIZE)
	{
		LOG_DEBUG("error: fd set is full\n");
		return;
	}
	
	pFD = &NetSelect->FD[NetSelect->lFD];
	NetSelect->lFD++;
	
	pFD->FD = FD;
	pFD->OpFlag = OpFlag;
}


int Net_Select(TNetSelect *NetSelect, int Timeout)
{
	TNetSelectFD *pFD;
	int i, MaxFD, Result;
	struct timeval TV, *pTV = NULL;
	
	
	//LOG_TRACE();
	
	if(!NetSelect)
		return 0;
	
	MaxFD = 0;
	
	// wait for incoming packet
	FD_ZERO2(&NetSelect->ReadFD);
	FD_ZERO2(&NetSelect->WriteFD);
	FD_ZERO2(&NetSelect->ExceptFD);
	
	if(NetSelect->lFD <= 0)
		return 0;
	
	for(i=0;i<NetSelect->lFD;i++)
	{
		pFD = &NetSelect->FD[i];
		
		switch(pFD->OpFlag)
		{
			case NET_OP_ACCEPT:
				FD_SET2(pFD->FD, &NetSelect->ReadFD);
				MaxFD = MAX(pFD->FD, MaxFD);
				break;
			
			case NET_OP_CONNECT:
				FD_SET2(pFD->FD, &NetSelect->WriteFD);
#ifdef WIN32
				FD_SET2(pFD->FD, &NetSelect->ExceptFD);
#endif
				MaxFD = MAX(pFD->FD, MaxFD);
				break;
			
			case NET_OP_READ:
				FD_SET2(pFD->FD, &NetSelect->ReadFD);
				MaxFD = MAX(pFD->FD, MaxFD);
				break;
			
			case NET_OP_WRITE:
				FD_SET2(pFD->FD, &NetSelect->WriteFD);
				MaxFD = MAX(pFD->FD, MaxFD);
				break;
		}
	}
	
	if(Timeout >= 0)  // a negative value for Timeout makes select blocking
	{
		TV.tv_sec = Timeout / 1000;
		TV.tv_usec = (Timeout % 1000) * 1000;
		pTV = &TV;
	}
	
	Result = select(MaxFD + 1, (fd_set*)&NetSelect->ReadFD, (fd_set*)&NetSelect->WriteFD, (fd_set*)&NetSelect->ExceptFD, pTV);
	//LOG_DEBUG("select result: %d\n", Result);
	if(Result < 0)
	{
		int ErrorID = Net_GetLastError();
#if defined(LINUX) || defined(APPLE)
		if(ErrorID == EINTR || ErrorID == EAGAIN)
#else
		if(ErrorID == WSAEINTR)
#endif
		{
			// nothing to do, but reset FDSETs, in order to avoid strange behaviour on LINUX
			FD_ZERO2(&NetSelect->ReadFD);
			FD_ZERO2(&NetSelect->WriteFD);
			FD_ZERO2(&NetSelect->ExceptFD);
			return 0;
		}
		
		LOG_DEBUG("error: select(): %d\n", ErrorID);
	}
	
	return Result;
}


int Net_Select_Check(TNetSelect *NetSelect, int FD)
{
	TNetSelectFD *pFD;
	int i;
	
	
	//LOG_TRACE();
	
	if(!NetSelect)
		return 0;
	
	if(FD < 0)
		return 0;
	
	for(i=0;i<NetSelect->lFD;i++)
	{
		pFD = &NetSelect->FD[i];
		
		if(pFD->FD < 0)
			continue;
		
		if(pFD->FD != FD)
			continue;
		
		switch(pFD->OpFlag)
		{
			case NET_OP_ACCEPT:
			case NET_OP_READ:
			{
				if(FD_ISSET(pFD->FD, &NetSelect->ReadFD))
					return 1;
				break;
			}
			
			case NET_OP_CONNECT:
			{
				if(FD_ISSET(pFD->FD, &NetSelect->WriteFD))
				{
#if defined(LINUX) || defined(APPLE)
					int Error, k;
					k = sizeof(Error);
					
					if(getsockopt(pFD->FD, SOL_SOCKET, SO_ERROR, (char*)&Error, (socklen_t*)&k) < 0)
						return -1;
					
					// could not establish remote connection
					if(Error)
						return -1;
#endif
					return 1;
				}
				
#ifdef WIN32
				if(FD_ISSET(pFD->FD, &NetSelect->ExceptFD))
				{
					int Error, k;
					k = sizeof(Error);
					
					if(getsockopt(pFD->FD, SOL_SOCKET, SO_ERROR, (char*)&Error, (socklen_t*)&k) < 0)
						return -1;
					
					// could not establish remote connection
					if(Error)
						return -1;
				}
#endif
				break;
			}
			
			case NET_OP_WRITE:
			{
				if(FD_ISSET(pFD->FD, &NetSelect->WriteFD))
					return 1;
				break;
			}
		}
		break;
	}
	return 0;
}


int Net_GetHostIPEx(char *Hostname, uint32 **pdwIPList, int *plIPList)
{
	uint32 dwIP;
	int i;
	uint32 *dwIPList = NULL;
	
	
	// try parse IP address first
	dwIP = inet_addr(Hostname);
	if(dwIP != 0 && dwIP != INADDR_NONE)
	{
		if(plIPList)
		{
			dwIPList = malloc(sizeof(uint32));
			*plIPList = 1;
		}
		else
		{
			dwIPList = malloc(2 * sizeof(uint32));
			dwIPList[1] = 0;
		}
		dwIPList[0] = dwIP;
		*pdwIPList = dwIPList;
		
		return 1;
	}
	
	// then try resolv name
	{
		struct addrinfo *AddrInfoResult = NULL;
		struct addrinfo *pInfo = NULL;
		struct sockaddr_in *pAddrIn = NULL;
		int n;
		//char TmpBuf[20];
		
		
		if(getaddrinfo(Hostname, NULL, NULL, &AddrInfoResult) != 0)
		{
			//LOG_DEBUG("error: getaddrinfo()\n");
			return 0;
		}
		
		// count results
		n = 0;
		pInfo = AddrInfoResult;
		while(pInfo)
		{
			pAddrIn = (struct sockaddr_in*)pInfo->ai_addr;
			//dwIP = pAddrIn->sin_addr.s_addr;
			//LOG_DEBUG("%s => %s\n", Hostname, Net_DwordToIP(dwIP, TmpBuf));
			pInfo = pInfo->ai_next;
			n++;
		}
		
		if(n == 0)
		{
			if(AddrInfoResult)
				freeaddrinfo(AddrInfoResult);
			return 0;
		}
		
		if(plIPList)
		{
			dwIPList = malloc(n * sizeof(uint32));
			*plIPList = n;
		}
		else
		{
			dwIPList = malloc((n + 1) * sizeof(uint32));
			dwIPList[n] = 0;
		}
		
		pInfo = AddrInfoResult;
		for(i=0;i<n;i++)
		{
			pAddrIn = (struct sockaddr_in*)pInfo->ai_addr;
			dwIPList[i] = pAddrIn->sin_addr.s_addr;
			
			//dwIP = pAddrIn->sin_addr.s_addr;
			//LOG_DEBUG("%s => %s\n", Hostname, Net_DwordToIP(dwIP, TmpBuf));
			
			pInfo = pInfo->ai_next;
		}
		
		if(AddrInfoResult)
			freeaddrinfo(AddrInfoResult);
		
		*pdwIPList = dwIPList;
		
		return 1;
	}
}


int Net_GetHostIP(char *Hostname, uint32 *pdwIP)
{
	struct in_addr Addr;
	uint32 dwIP;
	int i;
	
	
	// try IP first
	dwIP = inet_addr(Hostname);
	
	// then resolv name
	if(dwIP == 0 || dwIP == INADDR_NONE)
	{
		struct hostent *Host;
		
		Host = gethostbyname(Hostname);
		if(Host)
		{
			if(Host->h_addrtype == 2 && Host->h_length == 4)
			{
				for(i=0;Host->h_addr_list[i]!=0;i++)
				{
					memcpy(&Addr, Host->h_addr_list[i], sizeof(struct in_addr));
					dwIP = Addr.s_addr;
					break;
				}
			}
		}
	}
	if(dwIP == 0 || dwIP == INADDR_NONE)
		return 0;
	
	if(pdwIP)
		*pdwIP = dwIP;
	
	return 1;
}


int Net_OpenUDPSocket(void)
{
	int Socket;
	
	
	Socket = socket(PF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if(Socket < 0)
	{
		LOG_DEBUG("error: socket(): %d\n", Net_GetLastError());
	}
	
	return Socket;
}


int Net_OpenTCPSocket(void)
{
	int Socket;
	
	
	Socket = socket(AF_INET, SOCK_STREAM, 0);
	if(Socket < 0)
	{
		LOG_DEBUG("error: socket(): %d\n", Net_GetLastError());
	}

	return Socket;
}


int Net_Connect(int Socket, uint32 dwIP, uint16 wPort)
{
	struct sockaddr_in Addr;
	
	
	memset(&Addr, 0, sizeof(struct sockaddr_in));
	Addr.sin_family = AF_INET;
	Addr.sin_port = wPort;
	Addr.sin_addr.s_addr = dwIP;
	
	if(connect(Socket, (struct sockaddr*)&Addr, sizeof(struct sockaddr_in)) < 0)
	{
		int Result = Net_GetLastError();
		switch(Result)
		{
#if defined(LINUX) || defined(APPLE)
 			case EINPROGRESS:
 			case EALREADY:
#else
 			case WSAEINPROGRESS:
#endif
				break;
			
			default:
				LOG_DEBUG("error: connect(): %d\n", Net_GetLastError());
				return 0;
		}
	}
	
	return 1;
}


int Net_ConnectNonBlock(int Socket, uint32 dwIP, uint16 wPort)
{
	int Result;
	struct sockaddr_in Addr;
	
	
	Net_SetOptionBlock(Socket, 0);
	
	memset(&Addr, 0, sizeof(struct sockaddr_in));
	Addr.sin_family = AF_INET;
	Addr.sin_port = wPort;
	Addr.sin_addr.s_addr = dwIP;
	
	if(connect(Socket, (struct sockaddr*)&Addr, sizeof(struct sockaddr_in)) < 0)
	{
		Result = Net_GetLastError();
		switch(Result)
		{
#if defined(LINUX) || defined(APPLE)
 			case EINPROGRESS:
 			case EALREADY:
#else
 			case WSAEWOULDBLOCK:
#endif
				break;
			
			default:
				LOG_DEBUG("error: connect(): %d\n", Net_GetLastError());
				return 0;
		}
	}
	
	return 1;
}


int Net_CheckNonBlockConnect(int Socket)
{
	int MaxFD, Result;
	struct timeval TV;
	fd_set WriteFD, ExceptFD;
	
	
	MaxFD = 0;
	
	FD_ZERO(&WriteFD);
	
	FD_SET(Socket, &WriteFD);
	MaxFD = MAX(Socket, MaxFD);
	
	ExceptFD = WriteFD;
	
	TV.tv_sec = 0;
	TV.tv_usec = 0;
	
#ifdef WIN32
	Result = select(MaxFD + 1, NULL, &WriteFD, &ExceptFD, &TV);
#else
	Result = select(MaxFD + 1, NULL, &WriteFD, NULL, &TV);
#endif
	
	if(Result == 0)
		return 0;
	
	if(Result < 0)
	{
		Result = Net_GetLastError();
		return -1;
	}
	
	if(FD_ISSET(Socket, &WriteFD))
	{
#if defined(LINUX) || defined(APPLE)
		int Error, k;
		k = sizeof(Error);
		
		if(getsockopt(Socket, SOL_SOCKET, SO_ERROR, (char*)&Error, (socklen_t*)&k) < 0)
			return -1;
		
		if(Error)
			return -1;
#endif
		
		// reset block state
		Net_SetOptionBlock(Socket, 1);
		
		return 1;
	}
	
#ifdef WIN32
	if(FD_ISSET(Socket, &ExceptFD))
	{
		int Error, k;
		k = sizeof(Error);
		
		if(getsockopt(Socket, SOL_SOCKET, SO_ERROR, (char*)&Error, (socklen_t*)&k) < 0)
			return -1;
		
		if(Error)
			return -1;
	}
#endif
	
	return 0;
}


// like connect(), but with an explicit timeout
int Net_ConnectWithTimeout(int Socket, uint32 dwIP, uint16 wPort, int Timeout)
{
	struct sockaddr_in Addr;
	
	
	memset(&Addr, 0, sizeof(struct sockaddr_in));
	Addr.sin_family = AF_INET;
	Addr.sin_port = wPort;
	Addr.sin_addr.s_addr = dwIP;
	
	if(!Timeout)
	{
		int Result;
		
		
		Result = connect(Socket, (struct sockaddr*)&Addr, sizeof(struct sockaddr_in));
		return (Result == 0);
	}
	else
	{
		int Result;
		
		
		if(!Net_SetOptionTimeout(Socket, Timeout, Timeout))
			return 0;
		
		if(connect(Socket, (struct sockaddr *)&Addr, sizeof(struct sockaddr_in)) < 0)
		{
			Result = Net_GetLastError();
			switch(Result)
			{
#if defined(LINUX) || defined(APPLE)
 				case EINPROGRESS:
 				case EALREADY:
#else
 				case WSAEINPROGRESS:
#endif
					break;
				
				default:
					LOG_DEBUG("error: connect(): %d\n", Net_GetLastError());
					return 0;
			}
		}
		
		return 1;
	}
}


int Net_BindSocketNoReuseAddr(int Socket, uint32 dwIP, uint16 wPort)
{
	struct sockaddr_in Addr;
	
	
#if defined(LINUX) || defined(APPLE)
	// set the close-on-exec flag to 1
	fcntl(Socket, F_SETFD, 1);
#endif
	
	memset(&Addr, 0, sizeof(struct sockaddr_in));
	Addr.sin_family = AF_INET;
	Addr.sin_port = wPort;
	Addr.sin_addr.s_addr = dwIP;
	
	if(bind(Socket, (struct sockaddr*)&Addr, sizeof(struct sockaddr_in)) < 0)
	{
		LOG_DEBUG("error: bind(): %d\n", Net_GetLastError());
		return 0;
	}
	
	return 1;
}


int Net_BindSocket(int Socket, uint32 dwIP, uint16 wPort)
{
	struct sockaddr_in Addr;
	int k;
	
	
#if defined(LINUX) || defined(APPLE)
	// set the close-on-exec flag to 1
	fcntl(Socket, F_SETFD, 1);
#endif
	
	k = 1;
	if(setsockopt(Socket, SOL_SOCKET, SO_REUSEADDR, (char*)&k, sizeof(k)) == -1)
	{
		LOG_DEBUG("error: setsockopt(): %d\n", Net_GetLastError());
		return 0;
	}
	
#ifdef FREEBSD
	k = 1;
	if(setsockopt(Socket, SOL_SOCKET, SO_REUSEPORT, (char*)&k, sizeof(k)) == -1)
	{
		LOG_DEBUG("error: setsockopt(): %d\n", Net_GetLastError());
		return 0;
	}
#endif
	
	memset(&Addr, 0, sizeof(struct sockaddr_in));
	Addr.sin_family = AF_INET;
	Addr.sin_port = wPort;
	Addr.sin_addr.s_addr = dwIP;
	
	if(bind(Socket, (struct sockaddr*)&Addr, sizeof(struct sockaddr_in)) < 0)
	{
		LOG_DEBUG("error: bind(): %d\n", Net_GetLastError());
		return 0;
	}
	
	return 1;
}


int Net_Listen(int Socket, int Backlog)
{
	if(Backlog <= 0)
		Backlog = LISTEN_BACKLOG;
	
	if(listen(Socket, Backlog) < 0)
	{
		LOG_DEBUG("error: listen(): %d\n", Net_GetLastError());
		return 0;
	}
	
	return 1;
}


int Net_Accept(int ListenSocket, int *pConnSocket, uint32 *pdwIP, uint16 *pwPort)
{
	int k, ConnSocket;
	struct sockaddr_in Addr;
	
	
	k = sizeof(struct sockaddr_in);
	ConnSocket = accept(ListenSocket, (struct sockaddr*)&Addr, (socklen_t*)&k);
	if(ConnSocket < 0)
	{
		int ErrorID = Net_GetLastError();
#if defined(LINUX) || defined(APPLE)
		if(ErrorID == EINTR || ErrorID == EAGAIN)
#else
		if(ErrorID == WSAEINTR)
#endif
		{
			*pConnSocket = -1;
			return 0;
		}
		else
		{
			LOG_DEBUG("error: accept(): %d\n", ErrorID);
			return 0;
		}
	}
	
	*pConnSocket = ConnSocket;
	if(pdwIP)
		*pdwIP = Addr.sin_addr.s_addr;
	if(pwPort)
		*pwPort = Addr.sin_port;
	
	return 1;
}


int Net_AcceptWithTimeout(int ListenSocket, int *pConnSocket, int Timeout, uint32 *pdwIP, uint16 *pwPort)
{
	int MaxFD, Result, k;
	fd_set ReadFD;
	struct timeval TV;
	struct sockaddr_in Addr;
	
	
	if(Timeout < 0)
		return Net_Accept(ListenSocket, pConnSocket, pdwIP, pwPort);
	
	while(1)
	{
		MaxFD = 0;
		
		// wait for incoming packet
		FD_ZERO(&ReadFD);
		
		// add udp socket
		FD_SET(ListenSocket, &ReadFD);
		MaxFD = MAX(ListenSocket, MaxFD);
		
		TV.tv_sec = Timeout / 1000;
		TV.tv_usec = (Timeout % 1000) * 1000;
		Result = select(MaxFD + 1, &ReadFD, NULL, NULL, &TV);
		
		if(Result == 0)
		{
			return 0;
		}
		else if(Result < 0)
		{
			int ErrorID = Net_GetLastError();
#if defined(LINUX) || defined(APPLE)
			if(ErrorID == EINTR || ErrorID == EAGAIN)
#else
			if(ErrorID == WSAEINTR)
#endif
				continue;
			
			LOG_DEBUG("error: select(): %d\n", ErrorID);
			break;
		}
		
		// handles tcp accept here
		if(FD_ISSET(ListenSocket, &ReadFD))
		{
			int ConnSocket;
			
			
			k = sizeof(struct sockaddr_in);
_handle_tcp_accept_:
			ConnSocket = accept(ListenSocket, (struct sockaddr*)&Addr, (socklen_t*)&k);
			if(ConnSocket < 0)
			{
				int ErrorID = Net_GetLastError();
#if defined(LINUX) || defined(APPLE)
				if(ErrorID == EINTR || ErrorID == EAGAIN)
#else
				if(ErrorID == WSAEINTR)
#endif
					goto _handle_tcp_accept_;
		
				LOG_DEBUG("error: accept(): %d\n", ErrorID);
				// fixme
				return 0;
			}
			
			*pConnSocket = ConnSocket;
			if(pdwIP)
				*pdwIP = Addr.sin_addr.s_addr;
			if(pwPort)
				*pwPort = Addr.sin_port;
			
			return 1;
		}
	}
	
	return 0;
}


void Net_CloseSocket(int *pSocket)
{
	if(pSocket)
	{
		if(*pSocket >= 0)
		{
#if defined(LINUX) || defined(APPLE)
			close(*pSocket);
#else
			closesocket(*pSocket);
#endif
			*pSocket = -1;
		}
	}
}


int Net_GetSockName(int Socket, uint32 *pdwIP, uint16 *pwPort)
{
	struct sockaddr_in Addr;
	int k;
	
	
	k = sizeof(Addr);
	if(getsockname(Socket, (struct sockaddr*)&Addr, (socklen_t*)&k) != -1)
	{
		if(pdwIP)
			*pdwIP = Addr.sin_addr.s_addr;
		if(pwPort)
			*pwPort = Addr.sin_port;
		return 1;
	}
	return 0;
}


int Net_GetPeerName(int Socket, uint32 *pdwIP, uint16 *pwPort)
{
	struct sockaddr_in Addr;
	int k;
	
	k = sizeof(Addr);
	if(getpeername(Socket, (struct sockaddr*)&Addr, (socklen_t*)&k) != -1)
	{
		if(pdwIP)
			*pdwIP = Addr.sin_addr.s_addr;
		if(pwPort)
			*pwPort = Addr.sin_port;
		return 1;
	}
	
	return 0;
}


int Net_Write(int Socket, uint8 *Buffer, int szBuffer)
{
	int Result;
	
_again_:
#if defined(LINUX) || defined(APPLE)
	Result = write(Socket, (char*)Buffer, szBuffer);
#else
	Result = send(Socket, (char*)Buffer, szBuffer, 0);
#endif
	if(Result < 0)
	{
		int ErrorID = Net_GetLastError();
#if defined(LINUX) || defined(APPLE)
		if(ErrorID == EINTR)
#else
		if(ErrorID == WSAEINTR)
#endif
			goto _again_;
		LOG_DEBUG("error: write(): %d\n", ErrorID);
		return -1;
	}
	return Result;
}


int Net_WriteBlock(int Socket, uint8 *Buffer, int szBuffer)
{
	int szToWrite, szWrite;
	
	if(Net_GetSocketType(Socket) != SOCKET_TYPE_TCP)
		return -1;
	
	szToWrite = szBuffer;
	while(szToWrite > 0)
	{
		szWrite = Net_Write(Socket, Buffer + szBuffer - szToWrite, szToWrite);
		if(szWrite <= 0)
		{
			LOG_DEBUG("error: Net_Write()\n");
			return 0;
		}
		szToWrite -= szWrite;
	}
	
	return 1;
}


int Net_Read(int Socket, uint8 *Buffer, int szBuffer)
{
	int Result;
	
_again_:
#if defined(LINUX) || defined(APPLE)
	Result = read(Socket, (char*)Buffer, szBuffer);
#else
	Result = recv(Socket, (char*)Buffer, szBuffer, 0);
#endif
	if(Result < 0)
	{
		int ErrorID = Net_GetLastError();
#if defined(LINUX) || defined(APPLE)
		if(ErrorID == EINTR)
#else
		if(ErrorID == WSAEINTR)
#endif
			goto _again_;
		LOG_DEBUG("error: read(): %d\n", ErrorID);
		return -1;
	}
	return Result;
}


int Net_ReadBlock(int Socket, uint8 *Buffer, int szBuffer)
{
	int szToRead, szRead;
	
	if(Net_GetSocketType(Socket) != SOCKET_TYPE_TCP)
		return -1;
	
	szToRead = szBuffer;
	while(szToRead > 0)
	{
		szRead = Net_Read(Socket, Buffer + szBuffer - szToRead, szToRead);
		if(szRead <= 0)
		{
			LOG_DEBUG("error: Net_Read()\n");
			return 0;
		}
		szToRead -= szRead;
	}
	
	return 1;
}


int Net_SendTo(int Socket, uint8 *Buffer, int szBuffer, uint32 dwIP, uint16 wPort)
{
	struct sockaddr_in Addr;
	int Result;
	
	memset(&Addr, 0, sizeof(Addr));
	Addr.sin_family = AF_INET;
	Addr.sin_addr.s_addr = dwIP;
	Addr.sin_port = wPort;
	
_again_:
	Result = sendto(Socket, Buffer, szBuffer, 0, (struct sockaddr *)&Addr, sizeof(Addr));
	if(Result < 0)
	{
		int ErrorID = Net_GetLastError();
#if defined(LINUX) || defined(APPLE)
		if(ErrorID == EINTR)
#else
		if(ErrorID == WSAEINTR)
#endif
			goto _again_;
		LOG_DEBUG("error: sendto(): %d\n", ErrorID);
		return -1;
	}
	return Result;
}


int Net_RecvFrom(int Socket, uint8 *Buffer, int szBuffer, uint32 *pdwIP, uint16 *pwPort)
{
	struct sockaddr_in Addr;
	int Result, k;
	
	
	memset(&Addr, 0, sizeof(Addr));
	k = sizeof(Addr);
	
_again_:
	Result = recvfrom(Socket, Buffer, szBuffer, 0, (struct sockaddr *)&Addr, (socklen_t*)&k);
	if(Result < 0)
	{
		int ErrorID = Net_GetLastError();
#if defined(LINUX) || defined(APPLE)
		if(ErrorID == EINTR)
#else
		if(ErrorID == WSAEINTR)
#endif
			goto _again_;
		//LOG_DEBUG("error: recvfrom(): %d\n", ErrorID);
		return -1;
	}
	
	if(pdwIP)
		*pdwIP = Addr.sin_addr.s_addr;
	if(pwPort)
		*pwPort = Addr.sin_port;
	
	return Result;
}


int Net_GetSocketType(int Socket)
{
	int Type, k;
	
	k = sizeof(int);
	if(getsockopt(Socket, SOL_SOCKET, SO_TYPE, (void*)&Type, (void*)&k) < 0)
		return SOCKET_TYPE_NONE;
	
	if(Type == SOCK_STREAM)
		return SOCKET_TYPE_TCP;
	
	if(Type == SOCK_DGRAM)
		return SOCKET_TYPE_UDP;
	
	return SOCKET_TYPE_NONE;
}
