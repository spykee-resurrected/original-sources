
#ifndef _INC_PORTFORWARDING_H_
#define _INC_PORTFORWARDING_H_

#include <Types.h>
#include <Comm.h>


typedef struct
{
	uint8 Status;
	uint32 TimeOfLastEvent;

	uint16 NATPort;    // port open on the NAT router
	uint16 HostPort;   // port on the host to which packets are redirected

	int ListenSocket;
	int ConnSocket;

} T_PortForwarding;


T_PortForwarding * PortForwarding_Open();
int PortForwarding_Setup(T_PortForwarding * pPortForwarding, uint16 NATPort, uint16 HostPort);
int PortForwarding_Loop(T_PortForwarding * pPortForwarding, TPacket ** pPktToCB);
int PortForwarding_RecvCBMsg(T_PortForwarding * pPortForwarding, TPacket * pRcvdPkt, TPacket ** pPktToCB);
int PortForwarding_Close(T_PortForwarding * pPortForwarding);


#endif

