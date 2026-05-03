
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef	WIN32
#include <windows.h>
#endif

#include <Comm.h>
#include <NetHelpers.h>
#include <Log.h>
#include <Types.h>
#include <CliParser.h>
#include <Strings.h>
#include <Hash.h>


static char TmpIPBuf[20];
#define INT_TO_IP(ip)	(Net_DwordToIP(ip, TmpIPBuf))

//static uint8	Buffer[PACKET_DATA_SIZE_MAX];
// functions for pkt to buffer, buffer to pkt, pkt formatting, etc...


static TPacket * Packet_CreateEmpty()
{
	// This function should be used for receiving a packet
	
	TPacket *Packet;

	LOG_TRACE();

	Packet = malloc(sizeof(TPacket));
	memset(Packet, 0, sizeof(TPacket));
	
	return Packet;
}


static TPacket * Packet_Create(uint8 Type)
{
	// This function should be used for sending a packet
	
	TPacket *Packet;

	LOG_TRACE();

	Packet = malloc(sizeof(TPacket));
	memset(Packet, 0, sizeof(TPacket));
	
	if(!Packet)
		return 0;

	memcpy(Packet->Buffer, PACKET_SIGNATURE, 4);
	Packet->Buffer[4] = Type;
	
	Packet->Type = Type;
	Packet->lBuffer = PACKET_HDR_SIZE;  // Two additional bytes are used to record data size

	return Packet;
}


void Packet_Destroy(TPacket *Packet)
{
	LOG_TRACE();

	if(Packet)
		free(Packet);
}


void Packet_GetAttr(TPacket * pPacket, uint8 AttrID, TPktAttr ** pAttr)
{
	TPktAttr * Attr;
	int i;

	LOG_TRACE();

	if(!pPacket || !pAttr)
	{
		*pAttr = NULL;
		return;
	}

	for(i = 0; i < pPacket->lAttr; i++)
	{
		Attr = pPacket->Attr[i];
		if(Attr->ID == AttrID)
		{
			*pAttr = Attr;
			return;
		}
	}

	*pAttr = NULL;
	return;
}


static int Packet_AddAttr(TPacket *Packet, uint8 ID, uint8 *Data, int szData)
{
	LOG_TRACE();

	if(!Packet)
		return 0;
		
	if(!Data && szData > 0)
		return 0;
	
	if(Packet->lBuffer + szData + 2 > PACKET_SIZE_MAX)
		return 0;

	if(Packet->lAttr >= PACKET_ATTR_MAX)
		return 0;

	TPktAttr *pAttr = (TPktAttr*)&Packet->Buffer[Packet->lBuffer];

	pAttr->ID = ID;
	pAttr->szData = szData;
	memcpy(pAttr->Data, Data, szData);
	Packet->lBuffer += szData + 2;
	Packet->Attr[Packet->lAttr] = pAttr;
	Packet->lAttr++;

	return 1;
}


static void Packet_Dump(TPacket *Packet)
{
	LOG_DEBUG("*** packet dump ***\n");
	if(!Packet)
	{
		LOG_DEBUG("<emtpy>\n");
	}
	else
	{
		char *IDString = NULL, *TypeString = NULL;
		TPktAttr *pAttr = NULL;
		char Buffer[PACKET_ATTR_SIZE_MAX*3+1];
		int i;
		
		
		switch(Packet->Type)
		{
			case PACKET_AUTH_REQUEST:
				TypeString = "AUTH_REQUEST";
				break;
			case PACKET_AUTH_CHALLENGE:
				TypeString = "AUTH_CHALLENGE";
				break;
			case PACKET_AUTH_FAILED:
				TypeString = "AUTH_FAILED";
				break;
			case PACKET_KEEP_ALIVE:
				TypeString = "KEEP_ALIVE";
				break;
			case PACKET_CONNECT_CB:
				TypeString = "CONNECT_CB";
				break;
			case PACKET_CONNECT_TARGET:
				TypeString = "CONNECT_TARGET";
				break;
			case PACKET_TARGET_NOT_FOUND:
				TypeString = "TARGET_NOT_FOUND";
				break;
			case PACKET_TARGET_NOT_AVAILABLE:
				TypeString = "TARGET_NOT_AVAILABLE";
				break;
			case PACKET_TARGET_AVAILABLE:
				TypeString = "TARGET_AVAILABLE";
				break;
			case PACKET_CONNECTING_CB:
				TypeString = "CONNECTING_CB";
				break;
			case PACKET_TARGET_READY:
				TypeString = "TARGET_READY";
				break;
			case PACKET_INIT_PORT_FWD:
				TypeString = "INIT_PORT_FWD";
				break;
			case PACKET_NO_PORT_FWD:
				TypeString = "NO_PORT_FWD";
				break;
			case PACKET_PORT_FWD_RDY:
				TypeString = "PORT_FWD_RDY";
				break;
			case PACKET_TRY_DIRECT_CONN:
				TypeString = "TRY_DIRECT_CONN";
				break;
			case PACKET_INIT_TRAVERSAL:
				TypeString = "INIT_TRAVERSAL";
				break;
			case PACKET_TRAVERSAL_READY:
				TypeString = "TRAVERSAL_READY";
				break;
			case PACKET_TRY_TRAVERSAL:
				TypeString = "TRY_TRAVERSAL";
				break;
			case PACKET_CONNECTION_TEST:
				TypeString = "CONNECTION_TEST";
				break;
			case PACKET_CONNECTION_SUCCESS:
				TypeString = "CONNECTION_SUCCESS";
				break;
			case PACKET_CONNECTION_FAILED:
				TypeString = "CONNECTION_FAILED";
				break;
			default:
				TypeString = "<UNK>";
				break;
		}
		
		LOG_DEBUG("  type:  %s (%d)\n", TypeString, Packet->Type);
		
		LOG_DEBUG("  attrs: (%d)\n", Packet->lAttr);
		
		for(i=0;i<Packet->lAttr;i++)
		{
			pAttr = Packet->Attr[i];
			
			switch(pAttr->ID)
			{
				case PACKET_ATTR_ID_NONE:
					IDString = "NONE";
					break;
				case PACKET_ATTR_ID_LOGIN:
					IDString = "LOGIN";
					break;
				case PACKET_ATTR_ID_SERVICE:
					IDString = "SERVICE";
					break;
				case PACKET_ATTR_ID_DOMAIN:
					IDString = "DOMAIN";
					break;
				case PACKET_ATTR_ID_SALT:
					IDString = "SALT";
					break;
				case PACKET_ATTR_ID_UID:
					IDString = "UID";
					break;
				case PACKET_ATTR_ID_HASH:
					IDString = "HASH";
					break;
				case PACKET_ATTR_ID_IP:
					IDString = "IP";
					break;
				case PACKET_ATTR_ID_PORT:
					IDString = "PORT";
					break;
				default:
					IDString = "<UNK>";
					break;
			}
			
			LOG_DEBUG("    id: %s (%d)\n", IDString, pAttr->ID);
			LOG_DEBUG("      data-size: %d\n", pAttr->szData);
			
			if(!String_Escape(pAttr->Data, pAttr->szData, Buffer, sizeof(Buffer), ESCAPE_OPT_ALL|ESCAPE_OPT_NOESCAPECHAR))
				strcpy(Buffer, "<unreadable>");
			//LOG_DEBUG("      data:      [%.*s]\n", pAttr->szData, pAttr->Data);
			LOG_DEBUG("      data:      [%s]\n", Buffer);
		}
	}
	LOG_DEBUG("*** packet dump ***\n");
}


static int Packet_FromBuffer(TPacket *pPacket)
{
	// This function mostly checks correctness of received data
	// and initializes attributes pointers
	
	TPktAttr *pAttr = NULL;
	uint8 *pBufAttr, *pBuffer;
	int szData;
	
	LOG_TRACE();

	if(!pPacket)
		return 0;
		
	pBuffer = pPacket->Buffer;

	if(memcmp(pBuffer, PACKET_SIGNATURE, 4) != 0)
	{
		LOG_DEBUG("error: invalid packet signature\n");
		return 0;
	}

	pPacket->Type = pBuffer[4];

	if(pPacket->Type > PACKET_TYPE_MAXID)
	{
		LOG_DEBUG("error: invalid packet type: %d\n", (int)pPacket->Type);
		return 0;
	}

	szData = ((int)pBuffer[5]) + ((int)pBuffer[6]) * 256;
	if(pPacket->lBuffer != (int)(PACKET_HDR_SIZE + szData))
	{
		LOG_DEBUG("error: invalid packet length (%d/%d)\n", pPacket->lBuffer, PACKET_HDR_SIZE + szData);
		return 0;
	}

	if(szData)
	{
		pBufAttr = pBuffer + PACKET_HDR_SIZE;
		while(1)
		{
			pAttr = (TPktAttr*)pBufAttr;

			if(pAttr->ID > PACKET_ATTR_MAXID)
			{
				LOG_DEBUG("error: invalid attr %d id: %d\n", pPacket->lAttr, pAttr->ID);
				return 0;
			}

			if((int)pAttr->szData + 2 + (int)(pBufAttr - pPacket->Buffer) > pPacket->lBuffer)
			{
				LOG_DEBUG("error: invalid attr %d size: %d\n", pPacket->lAttr, pAttr->szData);
				return 0;
			}

			// this Attr is ok
			pPacket->Attr[pPacket->lAttr] = pAttr;
			pPacket->lAttr++;
			pBufAttr += (int)pAttr->szData + 2;

			if((int)(pBufAttr - pBuffer) >= pPacket->lBuffer)
				break;

			if(pPacket->lAttr > PACKET_ATTR_MAX)
			{
				LOG_DEBUG("error: maximum attr exceeded (%d/%d)\n", pPacket->lAttr, PACKET_ATTR_MAX);
				return 0;
			}
		}
	}

	return 1;
}


int Comm_RecvFromTCPSocket(int Socket, TPacket **pPacket)
{
	TPktAttr *pAttr = NULL;
	TPacket * Packet = NULL;
	uint8 * pBuffer, *pData, *pBufAttr;
	int /*Result, */szData;
	
	
	LOG_TRACE();
	
	if(Socket < 0 || !pPacket)
		return 0;
	
	Packet = Packet_CreateEmpty();
	pBuffer = Packet->Buffer;
	
	if(Net_ReadBlock(Socket, pBuffer, PACKET_HDR_SIZE) <= 0)
	{
		LOG_DEBUG("error: TCP connection closed\n");
		Packet_Destroy(Packet);
		return 0;
	}
	
	if(memcmp(pBuffer, PACKET_SIGNATURE, 4) != 0)
	{
		LOG_DEBUG("error: invalid packet signature %.*s\n", 4, pBuffer);
		Packet_Destroy(Packet);
		return 0;
	}

	Packet->Type = pBuffer[4];

	if(Packet->Type > PACKET_TYPE_MAXID)
	{
		LOG_DEBUG("error: invalid packet type: %d\n", (int)Packet->Type);
		Packet_Destroy(Packet);
		return 0;
	}

	szData = ((int)pBuffer[5]) + ((int)pBuffer[6]) * 256;
	Packet->lBuffer = PACKET_HDR_SIZE + szData;
	
	if(Packet->lBuffer > PACKET_SIZE_MAX)
	{
		LOG_DEBUG("error: packet length exceeded (%d/%d)\n", Packet->lBuffer, PACKET_SIZE_MAX);
		Packet_Destroy(Packet);
		return 0;
	}
	
	if(szData)
	{
		//int szToRead;
		
		pData = Packet->Buffer + PACKET_HDR_SIZE;		
		//szToRead = szData;
		
		if(Net_ReadBlock(Socket, pData, szData) <= 0)
		{
			LOG_DEBUG("error: Net_ReadBlock()\n");
			Packet_Destroy(Packet);
			return 0;
		}
		
		/*
		while(szToRead > 0)
		{
			Result = Net_Read(Socket, pData + szData - szToRead, szToRead);
			if(Result <= 0)
			{
				LOG_DEBUG("error: Net_Read() on packet data (%d/%d)\n", Result, szData);
				Packet_Destroy(Packet);
				return 0;
			}
			szToRead -= Result;
		}
		*/
		
		pBufAttr = pData;
		while(1)
		{
			pAttr = (TPktAttr*)pBufAttr;

			if(pAttr->ID > PACKET_ATTR_MAXID)
			{
				LOG_DEBUG("error: invalid attr %d id: %d\n", Packet->lAttr, pAttr->ID);
				Packet_Destroy(Packet);
				return 0;
			}

			if((int)pAttr->szData + 2 + (int)(pBufAttr - pData) > szData)
			{
				LOG_DEBUG("error: invalid attr %d size: %d\n", Packet->lAttr, pAttr->szData);
				Packet_Destroy(Packet);
				return 0;
			}

			// this Attr is ok
			Packet->Attr[Packet->lAttr] = pAttr;
			Packet->lAttr++;
			pBufAttr += (int)pAttr->szData + 2;

			if((int)(pBufAttr - pData) >= szData)
				break;

			if(Packet->lAttr > PACKET_ATTR_MAX)
			{
				LOG_DEBUG("error: maximum attr exceeded (%d/%d)\n", Packet->lAttr, PACKET_ATTR_MAX);
				Packet_Destroy(Packet);
				return 0;
			}
		}
	}
	
	Packet_Dump(Packet);
	*pPacket = Packet;
	
	return 1;
}


int Comm_RecvFromUDPSocket(int Socket, TPacket **pPacket, uint32 *pdwIP, uint16 *pwPort)
{
	TPacket * Packet;

	LOG_TRACE();
	
	if(Socket < 0 || !pPacket)
		return 0;
	
	Packet = Packet_CreateEmpty();
	
	Packet->lBuffer = Net_RecvFrom(Socket, Packet->Buffer, PACKET_SIZE_MAX, pdwIP, pwPort);
	if(Packet->lBuffer <= 0)
	{
		LOG_DEBUG("error: Net_RecvFrom()\n");
		Packet_Destroy(Packet);
		return 0;
	}

	if(!Packet_FromBuffer(Packet))
	{
		Packet_Destroy(Packet);
		return 0;
	}
	
	Packet_Dump(Packet);
	*pPacket = Packet;
	
	return 1;
}


int Comm_SendPacketTo(int Socket, TPacket * pPacket, uint32 dwDstIP, uint16 wDstPort)
{
	uint32 dwIP = 0;
	uint16 wPort = 0;
	int szWrite;

	LOG_TRACE();
	
	if(!pPacket)
	{
		LOG_DEBUG("warning, pPacket is NULL\n");
		return 1;
	}

	if(Socket < 0)
	{
		LOG_DEBUG("warning: socket number < 0\n");
		Packet_Destroy(pPacket);
		return 1;
	}
	
	// Update data size
	pPacket->Buffer[5] = (pPacket->lBuffer - PACKET_HDR_SIZE) % 256;
	pPacket->Buffer[6] = (pPacket->lBuffer - PACKET_HDR_SIZE) / 256;

	szWrite = Net_SendTo(Socket, pPacket->Buffer, pPacket->lBuffer, dwDstIP, wDstPort);
	if(szWrite != pPacket->lBuffer)
	{
		LOG_DEBUG("error: Net_SendTo(): %d/%d; error: %d\n", szWrite, pPacket->lBuffer, Net_GetLastError());
		Packet_Destroy(pPacket);
		return 0;
	}
	
	// Get destination IP and Port
	if(dwDstIP || wDstPort)
	{
		dwIP = dwDstIP;
		wPort = wDstPort;
	}
	else
	{
		Net_GetPeerName(Socket, &dwIP, &wPort);
	}
	
	LOG_DEBUG("packet sent to: %s:%d\n", INT_TO_IP(dwIP), ntohs(wPort));
	Packet_Dump(pPacket);
	
	Packet_Destroy(pPacket);
	return 1;
}


int Comm_SendMsgType0(int Socket, uint8 Type, uint32 dwDstIP, uint16 wDstPort)
{
	TPacket *pPacket;

	LOG_TRACE();

	pPacket = Packet_Create(Type);
	if(pPacket)
	{
		if(!Comm_SendPacketTo(Socket, pPacket, dwDstIP, wDstPort))
			return 0;
		
		return 1;
	}

	return 0;
}


int Comm_SendMsgType1(int Socket, uint8 Type, uint32 UID, uint32 dwDstIP, uint16 wDstPort)
{
	TPacket *pPacket;

	LOG_TRACE();

	pPacket = Packet_Create(Type);
	if(pPacket)
	{
		int z;
		z = htonl(UID);

		Packet_AddAttr(pPacket, PACKET_ATTR_ID_UID, (uint8 *)&z, 4);

		if(!Comm_SendPacketTo(Socket, pPacket, dwDstIP, wDstPort))
			return 0;
		
		return 1;
	}

	return 0;
}


int Comm_SendMsgType2(int Socket, uint8 Type, uint32 dwIP, uint16 wPort, uint32 dwDstIP, uint16 wDstPort)
{
	TPacket *pPacket;

	LOG_TRACE();

	pPacket = Packet_Create(Type);
	if(pPacket)
	{
		Packet_AddAttr(pPacket, PACKET_ATTR_ID_IP, (uint8 *)&dwIP, 4);
		Packet_AddAttr(pPacket, PACKET_ATTR_ID_PORT, (uint8 *)&wPort, 2);

		if(!Comm_SendPacketTo(Socket, pPacket, dwDstIP, wDstPort))
			return 0;
		
		return 1;
	}

	return 0;
}


int Comm_SendMsgTypeLSD(int Socket, uint8 Type, char * Login, char * Service, char * Domain, uint32 dwDstIP, uint16 wDstPort)
{
	TPacket *pPacket;

	LOG_TRACE();
	
	if(!Login || !Service ||!Domain)
	{
		LOG_DEBUG("pkt attribute is null\n");
		return 0;
	}

	pPacket = Packet_Create(Type);
	if(pPacket)
	{
		Packet_AddAttr(pPacket, PACKET_ATTR_ID_LOGIN, (uint8*) Login, strlen(Login));
		Packet_AddAttr(pPacket, PACKET_ATTR_ID_SERVICE, (uint8*) Service, strlen(Service));
		Packet_AddAttr(pPacket, PACKET_ATTR_ID_DOMAIN, (uint8*) Domain, strlen(Domain));
		
		if(!Comm_SendPacketTo(Socket, pPacket, dwDstIP, wDstPort))
			return 0;

		return 1;
	}

	return 0;
}


int Comm_SendMsgTypeSU(int Socket, uint8 Type, uint8 * Salt, int UID, uint32 dwDstIP, uint16 wDstPort)
{
	TPacket *pPacket;

	LOG_TRACE();
	
	if(!Salt)
	{
		LOG_DEBUG("pkt attribute is null\n");
		return 0;
	}

	pPacket = Packet_Create(Type);
	if(pPacket)
	{
		uint8 TmpBuf[16];
		memset(TmpBuf, 0, 16);
		int z;
		z = htonl(UID);

		Packet_AddAttr(pPacket, PACKET_ATTR_ID_SALT, Salt, 12);
		Packet_AddAttr(pPacket, PACKET_ATTR_ID_UID, (uint8 *)&z, 4);

		if(!Comm_SendPacketTo(Socket, pPacket, dwDstIP, wDstPort))
			return 0;

		return 1;
	}

	return 0;
}


int Comm_SendMsgTypeSPU(int Socket, uint8 Type, uint8 * Salt, char * Password, int UID, uint32 dwDstIP, uint16 wDstPort)
{
	TPacket *pPacket;
	int Len;

	LOG_TRACE();
	
	if(!Salt || !Password)
	{
		LOG_DEBUG("pkt attribute is null\n");
		return 0;
	}

	Len = strlen(Password);
	if(Len > PACKET_ATTR_SIZE_MAX-12)
	{
		LOG_DEBUG("error: password '%s' is too long, cannot be sent\n", Password);
		return 0;
	}

	pPacket = Packet_Create(Type);
	if(pPacket)
	{
		uint8 TmpBuf[PACKET_ATTR_SIZE_MAX];
		THashSHA1 Ctx;
		uint8 Digest[SHA1_DIGEST_SIZE];
		int z;
		z = htonl(UID);

		// compute hash of Salt concatenated with password
		memcpy(TmpBuf, Salt, 12);
		strncpy((char*) TmpBuf+12, Password, Len);
		Hash_SHA1_Init(&Ctx);
		Hash_SHA1_Update(&Ctx, TmpBuf, 12+Len);
		Hash_SHA1_Final(Digest, &Ctx);

		Packet_AddAttr(pPacket, PACKET_ATTR_ID_HASH, Digest, SHA1_DIGEST_SIZE);
		Packet_AddAttr(pPacket, PACKET_ATTR_ID_UID, (uint8 *)&z, 4);

		if(!Comm_SendPacketTo(Socket, pPacket, dwDstIP, wDstPort))
			return 0;

		return 1;
	}

	return 0;
}


int Comm_CreatePktType0(TPacket ** pPacket, uint8 Type)
{
	TPacket *Packet;
	
	LOG_TRACE();

	Packet = Packet_Create(Type);
	if(Packet)
	{
		*pPacket = Packet;
		return 1;
	}
	
	return 0;
}


int Comm_CreatePktType1(TPacket ** pPacket, uint8 Type, uint16 Port)
{
	TPacket *Packet;
	
	LOG_TRACE();

	Packet = Packet_Create(Type);
	if(Packet)
	{
		int z;
		z = htons(Port);
		Packet_AddAttr(Packet, PACKET_ATTR_ID_PORT, (uint8 *)&z, 4);
			
		*pPacket = Packet;
		return 1;
	}

	return 0;
}


int Comm_CreatePktType2(TPacket ** pPacket, uint8 Type, uint32 dwIP, uint16 wPort)
{
	TPacket *Packet;

	LOG_TRACE();

	Packet = Packet_Create(Type);
	if(Packet)
	{
		Packet_AddAttr(Packet, PACKET_ATTR_ID_IP, (uint8 *)&dwIP, 4);
		Packet_AddAttr(Packet, PACKET_ATTR_ID_PORT, (uint8 *)&wPort, 2);
			
		*pPacket = Packet;
		return 1;
	}

	return 0;
}


int Comm_CreatePktTypeLSD(TPacket ** pPacket, uint8 Type, char * Login, char * Service, char * Domain)
{
	TPacket *Packet;

	LOG_TRACE();
	
	if(!Login || !Service ||!Domain)
	{
		LOG_DEBUG("pkt attribute is null\n");
		return 0;
	}

	Packet = Packet_Create(Type);
	if(Packet)
	{
		Packet_AddAttr(Packet, PACKET_ATTR_ID_LOGIN, (uint8*) Login, strlen(Login));
		Packet_AddAttr(Packet, PACKET_ATTR_ID_SERVICE, (uint8*) Service, strlen(Service));
		Packet_AddAttr(Packet, PACKET_ATTR_ID_DOMAIN, (uint8*) Domain, strlen(Domain));
			
		*pPacket = Packet;
		return 1;
	}

	return 0;
}


int Comm_CreatePktTypeSU(TPacket ** pPacket, uint8 Type, uint8 * Salt, int UID)
{
	TPacket *Packet;

	LOG_TRACE();
	
	if(!Salt)
	{
		LOG_DEBUG("pkt attribute is null\n");
		return 0;
	}

	Packet = Packet_Create(Type);
	if(Packet)
	{
		uint8 TmpBuf[16];
		memset(TmpBuf, 0, 16);
		int z;
		z = htonl(UID);

		Packet_AddAttr(Packet, PACKET_ATTR_ID_SALT, Salt, 12);
		Packet_AddAttr(Packet, PACKET_ATTR_ID_UID, (uint8 *)&z, 4);
			
		*pPacket = Packet;
		return 1;
	}

	return 0;
}


int Comm_CreatePktTypeSPU(TPacket ** pPacket, uint8 Type, uint8 * Salt, char * Password, int UID)
{
	TPacket *Packet;
	int Len;

	LOG_TRACE();
	
	if(!Salt || !Password)
	{
		LOG_DEBUG("pkt attribute is null\n");
		return 0;
	}

	Len = strlen(Password);
	if(Len > PACKET_ATTR_SIZE_MAX-12)
	{
		LOG_DEBUG("error: password '%s' is too long, cannot be sent\n", Password);
		return 0;
	}

	Packet = Packet_Create(Type);
	if(Packet)
	{
		uint8 TmpBuf[PACKET_ATTR_SIZE_MAX];
		THashSHA1 Ctx;
		uint8 Digest[SHA1_DIGEST_SIZE];
		int z;
		z = htonl(UID);

		// compute hash of Salt concatenated with password
		memcpy(TmpBuf, Salt, 12);
		strncpy((char*) TmpBuf+12, Password, Len);
		Hash_SHA1_Init(&Ctx);
		Hash_SHA1_Update(&Ctx, TmpBuf, 12+Len);
		Hash_SHA1_Final(Digest, &Ctx);

		Packet_AddAttr(Packet, PACKET_ATTR_ID_HASH, Digest, SHA1_DIGEST_SIZE);
		Packet_AddAttr(Packet, PACKET_ATTR_ID_UID, (uint8 *)&z, 4);
			
		*pPacket = Packet;
		return 1;
	}

	return 0;
}
