/*
 * Copyright (c) 2008 by WaveStorm SAS
 * 
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <nattrav/libnattrav.h>

#include <NetHelpers.h>
#include <IPHelpers.h>
#include <Protocol.h>
#include <Log.h>
#include <Robot.h>
#include <Macros.h>
#include <Accounts.h>
#include <TimeTools.h>
#include <SSL.h>
#include <Strings.h>
#include <Robot.Connection.h>

#include "misc.h"
#include <sys/resource.h>

#include "Cfg.h"

#define NVRamCommit()	cfg_commit()
#define NVRamInit()		cfg_init()
#define NVRamSet(k,v)	cfg_set(k,v)
#define NVRamUnset(k)	cfg_rm(k)
#define NVRamGet(k)		cfg_get(k)
#define NVRamSuccess	0

#define DEFAULT_CIPHER	"ADH-AES128-SHA"

#define CB_RETRY_DELAY		12

#define NOW()	(time(NULL))


// connection info
int		g_IsConnected = 0;
int		g_IsLocal = 0;
uint32	g_dwPeerIP;
uint16	g_wPeerPort;
char	g_Login[64];
int		g_IsAdmin = 0;
int		g_LocalListenSocket = -1;
int		g_RemoteListenSocket = -1;
int		g_Socket = -1;
TSSLServer *g_SSLServer = NULL;
int		g_Nattrav_RetryTime;
void *	g_Nattrav = NULL;
int		g_NattravRetryTime;
char **	g_NatTravServers = NULL;
int		g_lNatTravServers = 0;
int		g_iNatTravServer = 0;

int		(*OnAuthenticate)(char *Login, char *Password);
void	(*OnLogin)(char *Login);
void	(*OnLogout)(void);


extern char *UID;
extern char *RemoteUID;
extern char *RemotePassword;
//extern char *NatTravServer;
extern char *NatTravTCPPorts;
extern char *NatTravUDPPorts;
extern char *NatTravPortForwardingRule;
extern char *SoftwareVersion;
extern int Activated;
extern char *SSLDHFile;
extern char *SSLCipher;


/*
 * MACRC32 (Mark Adler, Cyclic Redundancy Check 32-Bit)
 *
 * This hash function is based on the good old CRC-32 (Cyclic Redundancy
 * Check with 32 Bit) algorithm as invented by Mark Adler. It is one
 * of the hash functions with medium performance but with very good
 * distribution. So it can be considered as a rock solid general purpose
 * hash function. It should be used if good distribution is more
 * important than high performance.
 */

uint32 CRC32(uint8 *Key, int lKey)
{
	/* the CRC-32 table */
	static uint32 CRC32Array[256] = {
		0x00000000L, 0x77073096L, 0xee0e612cL, 0x990951baL, 0x076dc419L,
		0x706af48fL, 0xe963a535L, 0x9e6495a3L, 0x0edb8832L, 0x79dcb8a4L,
		0xe0d5e91eL, 0x97d2d988L, 0x09b64c2bL, 0x7eb17cbdL, 0xe7b82d07L,
		0x90bf1d91L, 0x1db71064L, 0x6ab020f2L, 0xf3b97148L, 0x84be41deL,
		0x1adad47dL, 0x6ddde4ebL, 0xf4d4b551L, 0x83d385c7L, 0x136c9856L,
		0x646ba8c0L, 0xfd62f97aL, 0x8a65c9ecL, 0x14015c4fL, 0x63066cd9L,
		0xfa0f3d63L, 0x8d080df5L, 0x3b6e20c8L, 0x4c69105eL, 0xd56041e4L,
		0xa2677172L, 0x3c03e4d1L, 0x4b04d447L, 0xd20d85fdL, 0xa50ab56bL,
		0x35b5a8faL, 0x42b2986cL, 0xdbbbc9d6L, 0xacbcf940L, 0x32d86ce3L,
		0x45df5c75L, 0xdcd60dcfL, 0xabd13d59L, 0x26d930acL, 0x51de003aL,
		0xc8d75180L, 0xbfd06116L, 0x21b4f4b5L, 0x56b3c423L, 0xcfba9599L,
		0xb8bda50fL, 0x2802b89eL, 0x5f058808L, 0xc60cd9b2L, 0xb10be924L,
		0x2f6f7c87L, 0x58684c11L, 0xc1611dabL, 0xb6662d3dL, 0x76dc4190L,
		0x01db7106L, 0x98d220bcL, 0xefd5102aL, 0x71b18589L, 0x06b6b51fL,
		0x9fbfe4a5L, 0xe8b8d433L, 0x7807c9a2L, 0x0f00f934L, 0x9609a88eL,
		0xe10e9818L, 0x7f6a0dbbL, 0x086d3d2dL, 0x91646c97L, 0xe6635c01L,
		0x6b6b51f4L, 0x1c6c6162L, 0x856530d8L, 0xf262004eL, 0x6c0695edL,
		0x1b01a57bL, 0x8208f4c1L, 0xf50fc457L, 0x65b0d9c6L, 0x12b7e950L,
		0x8bbeb8eaL, 0xfcb9887cL, 0x62dd1ddfL, 0x15da2d49L, 0x8cd37cf3L,
		0xfbd44c65L, 0x4db26158L, 0x3ab551ceL, 0xa3bc0074L, 0xd4bb30e2L,
		0x4adfa541L, 0x3dd895d7L, 0xa4d1c46dL, 0xd3d6f4fbL, 0x4369e96aL,
		0x346ed9fcL, 0xad678846L, 0xda60b8d0L, 0x44042d73L, 0x33031de5L,
		0xaa0a4c5fL, 0xdd0d7cc9L, 0x5005713cL, 0x270241aaL, 0xbe0b1010L,
		0xc90c2086L, 0x5768b525L, 0x206f85b3L, 0xb966d409L, 0xce61e49fL,
		0x5edef90eL, 0x29d9c998L, 0xb0d09822L, 0xc7d7a8b4L, 0x59b33d17L,
		0x2eb40d81L, 0xb7bd5c3bL, 0xc0ba6cadL, 0xedb88320L, 0x9abfb3b6L,
		0x03b6e20cL, 0x74b1d29aL, 0xead54739L, 0x9dd277afL, 0x04db2615L,
		0x73dc1683L, 0xe3630b12L, 0x94643b84L, 0x0d6d6a3eL, 0x7a6a5aa8L,
		0xe40ecf0bL, 0x9309ff9dL, 0x0a00ae27L, 0x7d079eb1L, 0xf00f9344L,
		0x8708a3d2L, 0x1e01f268L, 0x6906c2feL, 0xf762575dL, 0x806567cbL,
		0x196c3671L, 0x6e6b06e7L, 0xfed41b76L, 0x89d32be0L, 0x10da7a5aL,
		0x67dd4accL, 0xf9b9df6fL, 0x8ebeeff9L, 0x17b7be43L, 0x60b08ed5L,
		0xd6d6a3e8L, 0xa1d1937eL, 0x38d8c2c4L, 0x4fdff252L, 0xd1bb67f1L,
		0xa6bc5767L, 0x3fb506ddL, 0x48b2364bL, 0xd80d2bdaL, 0xaf0a1b4cL,
		0x36034af6L, 0x41047a60L, 0xdf60efc3L, 0xa867df55L, 0x316e8eefL,
		0x4669be79L, 0xcb61b38cL, 0xbc66831aL, 0x256fd2a0L, 0x5268e236L,
		0xcc0c7795L, 0xbb0b4703L, 0x220216b9L, 0x5505262fL, 0xc5ba3bbeL,
		0xb2bd0b28L, 0x2bb45a92L, 0x5cb36a04L, 0xc2d7ffa7L, 0xb5d0cf31L,
		0x2cd99e8bL, 0x5bdeae1dL, 0x9b64c2b0L, 0xec63f226L, 0x756aa39cL,
		0x026d930aL, 0x9c0906a9L, 0xeb0e363fL, 0x72076785L, 0x05005713L,
		0x95bf4a82L, 0xe2b87a14L, 0x7bb12baeL, 0x0cb61b38L, 0x92d28e9bL,
		0xe5d5be0dL, 0x7cdcefb7L, 0x0bdbdf21L, 0x86d3d2d4L, 0xf1d4e242L,
		0x68ddb3f8L, 0x1fda836eL, 0x81be16cdL, 0xf6b9265bL, 0x6fb077e1L,
		0x18b74777L, 0x88085ae6L, 0xff0f6a70L, 0x66063bcaL, 0x11010b5cL,
		0x8f659effL, 0xf862ae69L, 0x616bffd3L, 0x166ccf45L, 0xa00ae278L,
		0xd70dd2eeL, 0x4e048354L, 0x3903b3c2L, 0xa7672661L, 0xd06016f7L,
		0x4969474dL, 0x3e6e77dbL, 0xaed16a4aL, 0xd9d65adcL, 0x40df0b66L,
		0x37d83bf0L, 0xa9bcae53L, 0xdebb9ec5L, 0x47b2cf7fL, 0x30b5ffe9L,
		0xbdbdf21cL, 0xcabac28aL, 0x53b39330L, 0x24b4a3a6L, 0xbad03605L,
		0xcdd70693L, 0x54de5729L, 0x23d967bfL, 0xb3667a2eL, 0xc4614ab8L,
		0x5d681b02L, 0x2a6f2b94L, 0xb40bbe37L, 0xc30c8ea1L, 0x5a05df1bL,
		0x2d02ef8dL
	};
	uint32 Hash;
	
	/* compute hash with the help of the table */
	Hash = 0xffffffff;
	while(lKey-->0)
		Hash = CRC32Array[(Hash ^ *Key++) & 0xff] ^ (Hash >> 8);
	Hash ^= 0xffffffff;
	
	/* return the calculated hash value */
	return Hash;
}


void Connection_SetAuthenticateCb(int (*pOnAuthenticate)(char *Login, char *Password))
{
	OnAuthenticate = pOnAuthenticate;
}


void Connection_SetLoginCb(void (*pOnLogin)(char *Login))
{
	OnLogin = pOnLogin;
}


void Connection_SetLogoutCb(void (*pOnLogout)(void))
{
	OnLogout = pOnLogout;
}


void Connection_SetNatTravServer(char *NatTravServer)
{
	char **Array;
	int i, lArray, iSeedMAC;
	
	
	Array = String_Split(NatTravServer, ',', &lArray);
	if(!Array)
	{
		LOG_DEBUG("error: invalid nattrav server format: [%s]\n", NatTravServer);
		return;
	}
	
	// get a random number from default MAC address
	iSeedMAC = 0;
	{
		TInterfaceInfo *IPInfo;
		int i, lIPInfo;
		char *WirelessInterface = NULL;
		char MAC[20];
		
		
		MAC[0] = 0;
		
		WirelessInterface = NVRamGet("wifi_if");
		if(WirelessInterface)
		{
			if(IP_GetInterfaceTable(&IPInfo, &lIPInfo))
			{
				for(i=0;i<lIPInfo;i++)
				{
					if(strcmp(IPInfo[i].Name, WirelessInterface) == 0)
					{
						int iSeedMAC = (int)(CRC32(IPInfo[i].bMAC, 6) & 0x7fffffff);
						LOG_DEBUG("seed(mac) = %d\n", iSeedMAC);
						break;
					}
				}
				IP_FreeInterfaceTable(IPInfo, lIPInfo);
			}
			free(WirelessInterface);
		}
	}
	
	/*
	iSeedRand = 0;
	{
		FILE *File;
		
		File = fopen("/dev/urandom", "rb");
		if(File)
		{
			fread(&iSeedRand, 1, 4, File);
			fclose(File);
		}
		iSeedRand ^= Time_GetTick() ^ Time_GetTime();
		LOG_DEBUG("seed(rand) = %d\n", iSeedRand);
	}
	*/
	
	g_lNatTravServers = lArray;
	g_NatTravServers = malloc(lArray * sizeof(char*));
	memset(g_NatTravServers, 0, lArray * sizeof(char*));
	
	for(i=0;i<lArray;i++)
		g_NatTravServers[i] = Array[(i + iSeedMAC) % lArray];
	
	free(Array);
	
	LOG_DEBUG("nattrav servers: (%d)\n", lArray);
	for(i=0;i<lArray;i++)
		LOG_DEBUG("  [%s]\n", g_NatTravServers[i]);
}


int Connection_Init(char *LogFile)
{
	TRACE();
	
	SSL_Init();
	
	return Nattrav_Init(LogFile);
}


void Connection_Cleanup(void)
{
	TRACE();
	
	Nattrav_Cleanup();
}


int Connection_Open(void)
{
	g_LocalListenSocket = Net_OpenTCPSocket();
	if(g_LocalListenSocket < 0)
	{
		LOG_DEBUG("error: Net_OpenTCPSocket()\n");
		Connection_Cleanup();
		return 0;
	}
	
	if(!Net_BindSocket(g_LocalListenSocket, INADDR_ANY, htons(PROTO_PORT_TCP_LOCAL)))
	{
		LOG_DEBUG("error: Net_BindSocket()\n");
		Connection_Cleanup();
		return 0;
	}
	
	if(!Net_Listen(g_LocalListenSocket, 1))
	{
		LOG_DEBUG("error: Net_Listen()\n");
		Connection_Cleanup();
		return 0;
	}
	
	
	g_RemoteListenSocket = Net_OpenTCPSocket();
	if(g_RemoteListenSocket < 0)
	{
		LOG_DEBUG("error: Net_OpenTCPSocket()\n");
		Connection_Cleanup();
		return 0;
	}
	
	if(!Net_BindSocket(g_RemoteListenSocket, INADDR_ANY, htons((PROTO_PORT_TCP_LOCAL+1))))
	{
		LOG_DEBUG("error: Net_BindSocket()\n");
		Connection_Cleanup();
		return 0;
	}
	
	if(!Net_Listen(g_RemoteListenSocket, 1))
	{
		LOG_DEBUG("error: Net_Listen()\n");
		Connection_Cleanup();
		return 0;
	}
	
	
	g_NattravRetryTime = NOW() + CB_RETRY_DELAY;
	
	return 1;
}


void Connection_Close(void)
{
	Net_CloseSocket(&g_LocalListenSocket);
	Net_CloseSocket(&g_RemoteListenSocket);
	Net_CloseSocket(&g_Socket);
	SSL_Server_Close(g_SSLServer);
	g_SSLServer = NULL;
}


void Connection_CloseSession(void)
{
	if(g_IsConnected)
	{
		Net_CloseSocket(&g_Socket);
		SSL_Server_Close(g_SSLServer);
		g_SSLServer = NULL;
		OnLogout();
		
		g_IsConnected = 0;
		g_IsLocal = 0;
		g_Login[0] = 0;
		g_IsAdmin = 0;
		g_NattravRetryTime = NOW() + CB_RETRY_DELAY;
	}
}


static int Connection_SendLoginError(int Socket, SSL *SSL_Session, uint8 ErrorID)
{
	TPKConnection Connection;
	uint8 Buffer[2];
	
	Buffer[0] = 0;
	Buffer[1] = ErrorID;
	Connection.Socket = Socket;
	Connection.SSL_Session = SSL_Session;
	
	return PK_Write(&Connection, PACKET_TYPE_AUTH_REPLY, Buffer, 2);
}


static int Connection_SendLoginSuccess(int Socket, SSL *SSL_Session)
{
	TPKConnection Connection;
	uint8 Buffer[512], *pBuf;
	int lToken, lBuffer;
	
	
	// auth success reply
	pBuf = (uint8*)&Buffer[0];
	
	// success byte
	*pBuf++ = 1;
	
	// local uid
	lToken = strlen(UID);
	*pBuf++ = lToken;
	memcpy(pBuf, UID, lToken);
	pBuf += lToken;
	
	// remote uid
	lToken = strlen(RemoteUID);
	*pBuf++ = lToken;
	memcpy(pBuf, RemoteUID, lToken);
	pBuf += lToken;
	
	// remote password
	lToken = strlen(RemotePassword);
	*pBuf++ = lToken;
	memcpy(pBuf, RemotePassword, lToken);
	pBuf += lToken;
	
	// firmware version
	if(SoftwareVersion)
	{
		lToken = strlen(SoftwareVersion);
		*pBuf++ = lToken;
		memcpy(pBuf, SoftwareVersion, lToken);
		pBuf += lToken;
	}
	else
	{
		*pBuf++ = 0;
	}
	
	// activated state
	*pBuf++ = Activated;
	
	// streams format
	*pBuf++ = IMAGE_FORMAT_JPEG;
	if(g_IsLocal)
		*pBuf++ = SOUND_FORMAT_16BITS_16KHZ;	// local connection
	else
		*pBuf++ = SOUND_FORMAT_MULAW_8KHZ;		// remote connection
	
	lBuffer = (int)((char*)pBuf - (char*)&Buffer[0]);
	
	Connection.Socket = Socket;
	Connection.SSL_Session = SSL_Session;
	
	return PK_Write(&Connection, PACKET_TYPE_AUTH_REPLY, Buffer, lBuffer);
}


static int Connection_Login(int Socket, SSL *SSL_Session, char *Login, int szLogin)
{
	uint8 Buffer[1024], Type;
	TPKConnection Connection;
	char LoginIn[64], PasswordIn[64];
	int lBuffer, lLoginIn, lPasswordIn;
	
	
	//int Error, lBuffer;
	//char log_buf[128];
	
	
	TRACE();
	
	Connection.Socket = Socket;
	Connection.SSL_Session = SSL_Session;
	
	lBuffer = sizeof(Buffer);
	if(!PK_Read(&Connection, &Type, Buffer, &lBuffer))
	{
		LOG_DEBUG("error: PK_Read()\n");
		return 0;
	}
	
	if(Type != PACKET_TYPE_AUTH_REQUEST)
	{
		LOG_DEBUG("error: packet size exceeded\n");
		return 0;
	}
	
	lLoginIn = Buffer[0];
	if(lLoginIn > lBuffer)
	{
		LOG_DEBUG("error: invalid packet\n");
		return 0;
	}
	
	lPasswordIn = Buffer[lLoginIn + 1];
	if(lLoginIn + lPasswordIn + 2 != lBuffer)
	{
		LOG_DEBUG("error: invalid packet\n");
		return 0;
	}
	
	memcpy(LoginIn, &Buffer[1], lLoginIn);
	LoginIn[lLoginIn] = 0;
	memcpy(PasswordIn, &Buffer[lLoginIn + 2], lPasswordIn);
	PasswordIn[lPasswordIn] = 0;
	
	LOG_DEBUG("auth from [%s/%s]\n", LoginIn, PasswordIn);
	
	if(!OnAuthenticate(LoginIn, PasswordIn))
	{
		LOG_DEBUG("error: auth failed\n");
		return 0;
	}
	
	LOG_DEBUG("user %s connected\n", LoginIn);
	snprintf(Login, szLogin - 1, "%s", LoginIn);
	
	return 1;
}


static int Connection_SSL_Open(int Socket, TSSLServer **pSSLServer)
{
	TSSLServer *SSLServer;
	char *Cipher = NULL;
	uint32 dwStart;
	int Result;
	
	
	TRACE();
	
	if(!SSLDHFile)
	{
		LOG_DEBUG("error: invalid arguments\n");
		return 0;
	}
	
	Cipher = SSLCipher;
	if(!Cipher)
		Cipher = DEFAULT_CIPHER;
	
	SSLServer = SSL_Server_Open(NULL, NULL, NULL, SSLDHFile, Cipher);
	if(!SSLServer)
	{
		LOG_DEBUG("error: SSL_Server_Open()\n");
		return 0;
	}
	
	if(!Net_SetOptionBlock(Socket, 0))
	{
		LOG_DEBUG("error: Net_SetOptionBlock()\n");
		goto _error_;
	}
	
	if(!SSL_Server_SetFD(SSLServer, Socket))
	{
		LOG_DEBUG("error: SSL_Server_SetFD()\n");
		goto _error_;
	}
	
	dwStart = Time_GetTick();
	
	while(1)
	{
		Result = SSL_Server_Accept(SSLServer);
		if(Result < 0)
		{
			LOG_DEBUG("error: SSL_Server_Accept()\n");
			goto _error_;
		}
		
		if(Result == 0)
		{
			uint32 dwDelay = Time_GetRelativeTickCount(Time_GetTick(), dwStart);
			if(dwDelay >= 8 * 1000)
			{
				LOG_DEBUG("ssl connection timeout\n");
				goto _error_;
			}
		}
		
		if(Result > 0)
			break;
		
		Time_Sleep(10);
	}
	
	// ssl handshake done
	if(!Net_SetOptionBlock(Socket, 1))
	{
		LOG_DEBUG("error: Net_SetOptionBlock()\n");
		goto _error_;
	}
	
	*pSSLServer = SSLServer;
	return 1;
	
_error_:
	if(SSLServer)
		SSL_Server_Close(SSLServer);
	
	return 0;
}


static int Connection_Accept(int Socket, int IsLocal)
{
	char Login[64], TmpBuf[32];
	int IsAdmin = 0;
	SSL *SSL_Session = NULL;
	TSSLServer *SSLServer = NULL;
	uint32 dwIP;
	uint16 wPort;
	
	
	Net_GetPeerName(Socket, &dwIP, &wPort);
	LOG_DEBUG("new %s connection from %s\n", IsLocal?"local":"remote", Net_AddrToString(dwIP, wPort, TmpBuf));
	
	Net_SetOptionTimeout(Socket, 5000, 5000);
	
	if(!IsLocal)
	{
		// use ssl
		if(!Connection_SSL_Open(Socket, &SSLServer))
		{
			LOG_DEBUG("error: Connection_SSL_Open()\n");
			return 0;
		}
		SSL_Session = SSLServer->SSL_Session;
	}
	
	if(!Connection_Login(Socket, SSL_Session, Login, sizeof(Login)))
	{
		LOG_DEBUG("error: Connection_Login()\n");
		Connection_SendLoginError(Socket, SSL_Session, ERROR_AUTH_NOT_FOUND);
		SSL_Server_Close(SSLServer);
		return 0;
	}
	
	if(strcmp(Login, ADMIN_ACCOUNT) == 0)
		IsAdmin = 1;
	
	if(IsAdmin)
	{
		// admin can connect only if no other admin is connected
		if(g_IsConnected && g_IsAdmin)
		{
			LOG_DEBUG("error: admin is already connected\n");
			Connection_SendLoginError(Socket, SSL_Session, ERROR_AUTH_REFUSED);
			SSL_Server_Close(SSLServer);
			return 0;
		}
		
		// disconnect all other user
		Net_CloseSocket(&g_Socket);
		SSL_Server_Close(g_SSLServer);
		g_SSLServer = NULL;
		OnLogout();
	}
	else
	{
		if(g_IsConnected)
		{
			LOG_DEBUG("error: another user (%s) is already connected\n", g_Login);
			Connection_SendLoginError(Socket, SSL_Session, ERROR_AUTH_REFUSED);
			SSL_Server_Close(SSLServer);
			return 0;
		}
	}
	
	// default login behaviour
	g_IsConnected = 1;
	g_IsLocal = IsLocal;
	g_dwPeerIP = dwIP;
	g_wPeerPort = wPort;
	snprintf(g_Login, sizeof(g_Login), "%s", Login);
	g_IsAdmin = IsAdmin;
	g_Socket = Socket;
	g_SSLServer = SSLServer;
	if(IsLocal)
		Net_SetOptionTimeout(Socket, 30000, 30000);	// for wifi discovery behaviour
	
	OnLogin(Login);
	Connection_SendLoginSuccess(Socket, SSL_Session);
	
	// as connection is successful, we will declare ourself later to cb
	g_NattravRetryTime = NOW() + 3 * CB_RETRY_DELAY;
	
	return 1;
}


static void Connection_Nattrav_Close(void)
{
	TRACE();
	
	if(g_Nattrav)
	{
		Nattrav_Close(g_Nattrav);
		g_Nattrav = NULL;
	}
}


static int Connection_Nattrav_Open(char *Server)
{
	TRACE();
	
	
	if(!RemoteUID || !RemotePassword /*|| !NatTravServer*/)
	{
		LOG_DEBUG("error: invalid arguments\n");
		return 0;
	}
	
	//REPLACE_ALLOCATED_STRING(Server->Login, Login);
	//REPLACE_ALLOCATED_STRING(Server->Password, Password);
	//REPLACE_ALLOCATED_STRING(Server->ConnectionBroker, ConnectionBroker);
	
	// open nattrav object
	g_Nattrav = Nattrav_Open();
	if(!g_Nattrav)
	{
		LOG_DEBUG("error: Nattrav_Open()\n");
		return 0;
	}
	
	// init nattrav parameters
	if(!Nattrav_SetParameter(g_Nattrav, "type", "recipient"))
	{
		LOG_DEBUG("error: Nattrav_SetParameter(type)\n");
		goto _error_;
	}
	if(!Nattrav_SetParameter(g_Nattrav, "server", Server))
	{
		LOG_DEBUG("error: Nattrav_SetParameter(server)\n");
		goto _error_;
	}
	if(!Nattrav_SetParameter(g_Nattrav, "recipient-login", RemoteUID))
	{
		LOG_DEBUG("error: Nattrav_SetParameter(recipient-login)\n");
		goto _error_;
	}
	if(!Nattrav_SetParameter(g_Nattrav, "recipient-password", RemotePassword))
	{
		LOG_DEBUG("error: Nattrav_SetParameter(recipient-password)\n");
		goto _error_;
	}
	if(!Nattrav_SetParameter(g_Nattrav, "server-tcp-ports", NatTravTCPPorts))
	{
		LOG_DEBUG("error: Nattrav_SetParameter(server-tcp-ports)\n");
		goto _error_;
	}
	if(!Nattrav_SetParameter(g_Nattrav, "server-udp-ports", NatTravUDPPorts))
	{
		LOG_DEBUG("error: Nattrav_SetParameter(server-udp-ports)\n");
		goto _error_;
	}
	if(NatTravPortForwardingRule && NatTravPortForwardingRule[0])
	{
		if(!Nattrav_SetParameter(g_Nattrav, "port-forwarding", NatTravPortForwardingRule))
		{
			LOG_DEBUG("error: Nattrav_SetParameter(port-forwarding)\n");
			goto _error_;
		}
	}
	
	if(!Nattrav_SetParameter(g_Nattrav, "domain", "meccano"))
	{
		LOG_DEBUG("error: Nattrav_SetParameter(domain)\n");
		goto _error_;
	}
	if(!Nattrav_SetParameter(g_Nattrav, "service", "spykee"))
	{
		LOG_DEBUG("error: Nattrav_SetParameter(service)\n");
		goto _error_;
	}
	
	return 1;
_error_:
	Connection_Nattrav_Close();
	
	return 0;
}


void Connection_HeartBeat(int AllowDirectRemote, int *pHaveDataToRead)
{
	TNetSelect NetSelect;
	int Result, HaveDataToRead;
	
	
	*pHaveDataToRead = 0;
	
	// restart recipient if needed, if not locally connected
	if(AllowDirectRemote && !g_Nattrav && g_NattravRetryTime < NOW())
	{
		LOG_DEBUG("robot: create new nattrav listener on server [%s]\n", g_NatTravServers[g_iNatTravServer]);
		
		if(!Connection_Nattrav_Open(g_NatTravServers[g_iNatTravServer]))
		{
			LOG_DEBUG("error: Connection_Nattrav_Open()\n");
			g_NattravRetryTime = NOW() + 2 * CB_RETRY_DELAY;
		}
	}
	else if(!AllowDirectRemote && g_Nattrav)
	{
		LOG_DEBUG("robot: destroy new nattrav listener\n");
		Connection_Nattrav_Close();
	}
	
	
	// check incoming connection
	Net_Select_Reset(&NetSelect);
	Net_Select_Add(&NetSelect, g_LocalListenSocket, NET_OP_ACCEPT);
	Net_Select_Add(&NetSelect, g_RemoteListenSocket, NET_OP_ACCEPT);
	Result = Net_Select(&NetSelect, 0);
	if(Result > 0)
	{
		if(Net_Select_Check(&NetSelect, g_LocalListenSocket))
		{
			// new connection on local port
			char TmpBuf[32];
			int Socket;
			uint32 dwIP, dwLocalIP, dwLocalNetmask, dwGatewayIP;
			uint16 wPort;
			
_tcp_accept0_:
			if(!Net_Accept(g_LocalListenSocket, &Socket, &dwIP, &wPort))
			{
				if(errno == EINTR || errno == EAGAIN)
					goto _tcp_accept0_;	// try again
				
				LOG_DEBUG("error: Net_Accept(): %s\n", strerror(errno));
				return;
			}
			
			LOG_DEBUG("new connection from %s\n", Net_AddrToString(dwIP, wPort, TmpBuf));
			
			dwGatewayIP = IP_GetDefaultGateway();
			if(!dwGatewayIP)
			{
				// we don't have a default gw => we are in adhoc mode, so autorize all connections
				LOG_DEBUG("no default gateway: accepting connection\n");
			}
			else
			{
				if(!IP_GetDefaultInterfaceParams(NULL, 0, &dwLocalIP, &dwLocalNetmask, NULL))
				{
					LOG_DEBUG("error: IP_GetDefaultInterfaceParams()\n");
					Net_CloseSocket(&Socket);
					return;
				}
				
				if((dwLocalIP & dwLocalNetmask) != (dwIP & dwLocalNetmask))
				{
					LOG_DEBUG("connection from a non local machine: rejecting\n");
					Net_CloseSocket(&Socket);
					return;
				}
				
				if(dwIP == dwGatewayIP)
				{
					LOG_DEBUG("connection from our gateway: rejecting\n");
					Net_CloseSocket(&Socket);
					return;
				}
			}
			
			if(!Connection_Accept(Socket, 1))
			{
				Net_CloseSocket(&Socket);
				return;
			}
			
			// go on next loop
			return;
		}
		
		if(Net_Select_Check(&NetSelect, g_RemoteListenSocket))
		{
			// new connection on local port
			char TmpBuf[32];
			int Socket;
			uint32 dwIP;
			uint16 wPort;
			
_tcp_accept1_:
			if(!Net_Accept(g_RemoteListenSocket, &Socket, &dwIP, &wPort))
			{
				if(errno == EINTR || errno == EAGAIN)
					goto _tcp_accept1_;	// try again
				
				LOG_DEBUG("error: Net_Accept(): %s\n", strerror(errno));
				return;
			}
			
			LOG_DEBUG("new connection from %s\n", Net_AddrToString(dwIP, wPort, TmpBuf));
			LOG_DEBUG("connection on remote socket\n");
			
			if(!Connection_Accept(Socket, 0))
			{
				Net_CloseSocket(&Socket);
				return;
			}
			
			// go on next loop
			return;
		}
	}
	
	// check incoming nattrav connection
	if(AllowDirectRemote && g_Nattrav)
	{
		int Socket = -1;
		int ErrorID;
		
		
		Result = Nattrav_Connect(g_Nattrav, &ErrorID, &Socket);
		if(!Result)
		{
			LOG_DEBUG("error: Nattrav_Connect(): %d (%s)\n", ErrorID, Nattrav_ErrorString(ErrorID));
			g_NattravRetryTime = NOW() + CB_RETRY_DELAY;
			Connection_Nattrav_Close();
			
			if(ErrorID == NATTRAV_ERRORID_CONNECTION_WITH_CB || ErrorID == NATTRAV_ERRORID_INTERNAL)
			{
				LOG_DEBUG("rotating nattrav servers\n");
				LOG_DEBUG("  old id: %d\n", g_iNatTravServer);
				g_iNatTravServer = (g_iNatTravServer + 1) % g_lNatTravServers;
				LOG_DEBUG("  new id: %d\n", g_iNatTravServer);
				if(g_iNatTravServer == 0)
				{
					LOG_DEBUG("full rotation done, delaying retry\n");
					g_NattravRetryTime = NOW() + 25 * CB_RETRY_DELAY;
				}
			}
			return;
		}
		
		if(Socket >= 0)
		{
			LOG_DEBUG("robot: new nattrav connection\n");
			
			Connection_Nattrav_Close();
			
			// we have now a remote connection
			if(!Connection_Accept(Socket, 0))
			{
				Net_CloseSocket(&Socket);
				return;
			}
			
			return;
		}
	}
	
	if(!g_IsConnected)
	{
		Time_Sleep(150);
		return;
	}
	
	// check incoming data, as we are connected
	
	HaveDataToRead = 0;
	if(g_SSLServer && g_SSLServer->SSL_Session && SSL_pending(g_SSLServer->SSL_Session))
	{
		// we have SSL data to read
		HaveDataToRead = 1;
	}
	else
	{
		// we have to test the default socket
		if(g_Socket >= 0)
		{
			Net_Select_Reset(&NetSelect);
			Net_Select_Add(&NetSelect, g_Socket, NET_OP_READ);
			Result = Net_Select(&NetSelect, 1);
			if(Net_Select_Check(&NetSelect, g_Socket))
				HaveDataToRead = 1;
		}
	}
	
	*pHaveDataToRead = HaveDataToRead;
}


int Connection_HaveAdminPrivilege(void)
{
	/*
	LOG_DEBUG("HaveAdminPrivilege\n");
	LOG_DEBUG("  IsConnected:  %d\n", g_IsConnected);
	LOG_DEBUG("  IsAdmin:      %d\n", g_IsAdmin);
	LOG_DEBUG("  IsLocal:      %d\n", g_IsLocal);
	*/
	return g_IsConnected & g_IsAdmin & g_IsLocal;
}


int Connection_Write(uint8 Type, uint8 *Buffer, int szBuffer)
{
	TPKConnection C;
	
	C.Socket = g_Socket;
	C.SSL_Session = NULL;
	if(g_SSLServer)
		C.SSL_Session = g_SSLServer->SSL_Session;
	
	return PK_Write(&C, Type, Buffer, szBuffer);
}


int Connection_Read(uint8 *pType, uint8 *Buffer, int *pszBuffer)
{
	TPKConnection C;
	
	C.Socket = g_Socket;
	C.SSL_Session = NULL;
	if(g_SSLServer)
		C.SSL_Session = g_SSLServer->SSL_Session;
	
	return PK_Read(&C, pType, Buffer, pszBuffer);
}


int Connection_IsLocal(void)
{
	return g_IsConnected & g_IsLocal;
}
