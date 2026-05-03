#ifndef _INC_NET_HELPERS_H_
#define _INC_NET_HELPERS_H_

//	winsock error code:
//	http://msdn2.microsoft.com/en-us/library/ms740668.aspx

#ifdef WIN32
	//#define _WIN32_WINNT	0x0501
	#include <windows.h>
	#include <winsock2.h>
	#include <ws2tcpip.h>
	#define socklen_t int
	#define Net_GetLastError()	(WSAGetLastError())
#else
	#include <unistd.h>
	#include <netinet/in.h>
	#include <arpa/inet.h>
	#include <errno.h>
	#define Net_GetLastError()	(errno)
#endif

#define Net_ToNet16(v)	(htons(v))
#define Net_ToNet32(v)	(htonl(v))
#define Net_ToHost16(v)	(ntohs(v))
#define Net_ToHost32(v)	(ntohl(v))


#include <Types.h>

char *	Net_GetLastErrorString(uint32 ErrorID, char *TmpBuf, int szTmpBuf);

void	Net_Init(void);
void	Net_Cleanup(void);

char *	Net_DwordToIP(uint32 dwIP, char *TmpBuf);						// TmpBuf must be at least 16 bytes long: "xxx.xxx.xxx.xxx"
char *	Net_AddrToString(uint32 dwIP, uint16 wPort, char *TmpBuf);		// TmpBuf must be at least 22 bytes long: "xxx.xxx.xxx.xxx:xxxxx"
void	Net_StringToAddr(char *Host, uint32 *pdwIP, uint16 *pwPort);	// Host format: <hostname|ip>[:port]
uint32	Net_IPToDword(char *IPString);
int		Net_GetHostIP(char *Hostname, uint32 *pdwIP);
int		Net_GetHostIPEx(char *Hostname, uint32 **pdwIPList, int *plIPList);

void	Net_CloseSocket(int *Socket);
int		Net_OpenUDPSocket(void);
int		Net_OpenTCPSocket(void);

#define SOCKET_TYPE_NONE	0
#define SOCKET_TYPE_TCP		1
#define SOCKET_TYPE_UDP		2
int		Net_GetSocketType(int Socket);

int		Net_SetOptionBlock(int Socket, int Enable);
int		Net_SetOptionTimeout(int Socket, int RecvTimeout, int SendTimeout);
#define Net_SetOptionRecvTimeout(s, t)	(Net_SetOptionTimeout(s, t, 0))
#define Net_SetOptionSendTimeout(s, t)	(Net_SetOptionTimeout(s, 0, t))
int		Net_SetOptionBroadcast(int Socket, int Enable);
int		Net_SetOptionKeepAlive(int Socket, int Enable);
int		Net_SetOptionTcpNoDelay(int Socket, int Enable);
int		Net_SetOptionMulticastTTL(int Socket, int TTL);
int		Net_SetOptionMulticastIF(int Socket, uint32 dwIP);
int		Net_SetOptionMulticastMembership(int Socket, uint32 dwIFaceIP, uint32 dwMulticastIP);

int 	Net_Connect(int Socket, uint32 dwIP, uint16 wPort);
int 	Net_ConnectNonBlock(int Socket, uint32 dwIP, uint16 wPort);

// -1 => error, 0 => timeout, 1 => connected
int		Net_CheckNonBlockConnect(int Socket);
int		Net_ConnectWithTimeout(int Socket, uint32 dwIP, uint16 wPort, int Timeout);

//	INADDR_LOOPBACK does not work on win32 ? use htonl
int 	Net_BindSocketNoReuseAddr(int Socket, uint32 dwIP, uint16 wPort);
int		Net_BindSocket(int Socket, uint32 dwIP, uint16 wPort);
int		Net_Listen(int Socket);
int 	Net_Accept(int ListenSocket, int *pConnSocket, uint32 *pdwIP, uint16 *pwPort);
int		Net_AcceptWithTimeout(int ListenSocket, int *pConnSocket, int Timeout, uint32 *pdwIP, uint16 *pwPort);

int		Net_GetSockName(int Socket, uint32 *pdwIP, uint16 *pwPort);
int		Net_GetPeerName(int Socket, uint32 *pdwIP, uint16 *pwPort);

int		Net_SendTo(int Socket, uint8 *Buffer, int szBuffer, uint32 dwIP, uint16 wPort);
int		Net_RecvFrom(int Socket, uint8 *Buffer, int szBuffer, uint32 *pdwIP, uint16 *pwPort);
int		Net_Write(int Socket, uint8 *Buffer, int szBuffer);
int		Net_Read(int Socket, uint8 *Buffer, int szBuffer);


#define NET_OP_NONE			0	
#define NET_OP_ACCEPT		1
#define NET_OP_CONNECT		2
#define NET_OP_READ			3	
#define NET_OP_WRITE		4	

#define FDSET_SIZE	1024

#ifdef WIN32
typedef struct
{
	uint32	Count;
	int		Socket[FDSET_SIZE];
//	uint8	Bitmask[FDSET_SIZE / sizeof(uint8)];
	
}TFDSet;
#endif

typedef struct
{
	int		FD;
	uint8	OpFlag;
	
}TNetSelectFD;

typedef struct
{
	TNetSelectFD	FD[FDSET_SIZE];
	int				lFD;
	
#ifdef WIN32
	TFDSet			ReadFD;
	TFDSet			WriteFD;
	TFDSet			ExceptFD;
#else
	fd_set			ReadFD;
	fd_set			WriteFD;
	fd_set			ExceptFD;
#endif
	
}TNetSelect;


void	Net_Select_Reset(TNetSelect *NetSelect);
void	Net_Select_Add(TNetSelect *NetSelect, int FD, uint8 OpFlag);
int		Net_Select(TNetSelect *NetSelect, int Timeout);
int		Net_Select_Check(TNetSelect *NetSelect, int FD);

#endif
