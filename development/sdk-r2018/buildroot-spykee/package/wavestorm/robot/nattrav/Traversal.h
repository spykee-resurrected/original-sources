
#ifndef _INC_TRAVERSAL_H_
#define _INC_TRAVERSAL_H_

#include <Types.h>
#include <Comm.h>


typedef struct
{
	uint32 Status;

	int ListenSocket;
	int * ConnectSocket;
	int szConnectSocket;
	uint8 SocketError;

	int ConnectedSocket;

	int ConnectDelay;  //ms
	int ReconnectDelay;

	uint32 TimeOfLastConnect;
	uint32 TimeOfLastEvent;

	uint32 dwLocalIP;
	uint16 wLocalPort;
	uint32 dwRemoteIP;
	uint16  wRemotePort;

} T_Traversal;




T_Traversal * Traversal_Open();
int Traversal_Setup(T_Traversal * pTraversal, uint32 dwLocalIP, uint16 wLocalPort, uint8 szConnectSocket, int ConnectDelay, TPacket ** pPktToCB);
int Traversal_Loop(T_Traversal * pTraversal, TPacket ** pPktToCB);
int Traversal_RecvCBMsg(T_Traversal * pTraversal, TPacket * pRcvdPkt, TPacket ** pPktToCB);
int Traversal_Close(T_Traversal * pTraversal);


#endif

