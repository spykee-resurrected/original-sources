
#include <Types.h>

#ifndef _INC_COMM_H_
#define _INC_COMM_H_


//pkt sizes, attr sizes
#define PACKET_SIGNATURE		"NTRV"
#define PACKET_HDR_SIZE			(4 + sizeof(uint8) + sizeof(uint16))
#define PACKET_SIZE_MAX			1024
#define PACKET_DATA_SIZE_MAX	(PACKET_SIZE_MAX - PACKET_HDR_SIZE)
#define PACKET_ATTR_MAX			64
#define PACKET_ATTR_SIZE_MAX	64


// structure definitions
typedef struct
{
	uint8	ID;
	uint8	szData;
	uint8	Data[PACKET_ATTR_SIZE_MAX];

}TPktAttr;

typedef struct
{
	uint8	Type;

	uint8	Buffer[PACKET_SIZE_MAX];
	int		lBuffer;

	TPktAttr *Attr[PACKET_ATTR_MAX];	// Attr are only pointers to data stored in Buffer
	int		lAttr;

}TPacket;


// define msg types
// for target
#define PACKET_TYPE_NONE               0
#define PACKET_AUTH_REQUEST            1
#define PACKET_AUTH_CHALLENGE          2
#define PACKET_AUTH_FAILED             3
#define PACKET_KEEP_ALIVE              4
#define PACKET_CONNECT_CB              5
#define PACKET_CONNECT_TARGET          6
#define PACKET_TARGET_NOT_FOUND        7
#define PACKET_TARGET_NOT_AVAILABLE    8
#define PACKET_TARGET_AVAILABLE        9
#define PACKET_CONNECTING_CB          10
#define PACKET_TARGET_READY           11
// for port forwarding
#define PACKET_INIT_PORT_FWD          12
#define PACKET_NO_PORT_FWD            13
#define PACKET_PORT_FWD_RDY           14
#define PACKET_TRY_DIRECT_CONN        15
// for traversal
#define PACKET_INIT_TRAVERSAL         16
#define PACKET_TRAVERSAL_READY        17
#define PACKET_TRY_TRAVERSAL          18
// test connection
#define PACKET_CONNECTION_TEST        19
#define PACKET_CONNECTION_SUCCESS     20
#define PACKET_CONNECTION_FAILED      21

#define PACKET_TYPE_MAXID             21


// packet attributes
#define PACKET_ATTR_ID_NONE       0
#define PACKET_ATTR_ID_LOGIN      1
#define PACKET_ATTR_ID_SERVICE    2
#define PACKET_ATTR_ID_DOMAIN     3
#define PACKET_ATTR_ID_SALT       4
#define PACKET_ATTR_ID_UID        5
#define PACKET_ATTR_ID_HASH       6
#define PACKET_ATTR_ID_IP         7
#define PACKET_ATTR_ID_PORT       8

#define PACKET_ATTR_MAXID         8


// utilities
void Packet_GetAttr(TPacket * pPacket, uint8 AttrID, TPktAttr ** pAttr);
void Packet_Destroy(TPacket *Packet);
// receive packet
int Comm_RecvFromTCPSocket(int Socket, TPacket **pPacket);
int Comm_RecvFromUDPSocket(int Socket, TPacket **pPacket, uint32 *pdwIP, uint16 *pwPort);
// create packet
int Comm_CreatePktType0(TPacket ** pPacket, uint8 Type);
int Comm_CreatePktType1(TPacket ** pPacket, uint8 Type, uint16 Port);
int Comm_CreatePktType2(TPacket ** pPacket, uint8 Type, uint32 dwIP, uint16 wPort);
int Comm_CreatePktTypeLSD(TPacket ** pPacket, uint8 Type, char * Login, char * Service, char * Domain);
int Comm_CreatePktTypeSU(TPacket ** pPacket, uint8 Type, uint8 * Salt, int UID);
int Comm_CreatePktTypeSPU(TPacket ** pPacket, uint8 Type, uint8 * Salt, char * Password, int UID);
// send packet
int Comm_SendPacketTo(int Socket, TPacket * pPacket, uint32 dwDstIP, uint16 wDstPort);
// create and send packet
int Comm_SendMsgType0(int Socket, uint8 Type, uint32 dwDstIP, uint16 wDstPort);
int Comm_SendMsgType1(int Socket, uint8 Type, uint32 UID, uint32 dwDstIP, uint16 wDstPort);
int Comm_SendMsgType2(int Socket, uint8 Type, uint32 dwIP, uint16 wPort, uint32 dwDstIP, uint16 wDstPort);
int Comm_SendMsgTypeLSD(int Socket, uint8 Type, char * Login, char * Service, char * Domain, uint32 dwDstIP, uint16 wDstPort);
int Comm_SendMsgTypeSPU(int Socket, uint8 Type, uint8 * Salt, char * Password, int UID, uint32 dwDstIP, uint16 wDstPort);
int Comm_SendMsgTypeSU(int Socket, uint8 Type, uint8 * Salt, int UID, uint32 dwDstIP, uint16 wDstPort);


#endif

