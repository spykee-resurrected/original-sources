#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#if defined(WIN32)
#include <windows.h>
#include <winsock2.h>
#include <iphlpapi.h>
#elif defined(LINUX)
#include <linux/sockios.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <linux/if.h>
#include <errno.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#elif defined(APPLE)
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <errno.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#endif

#include <IPHelpers.h>
#include <NetHelpers.h>
#include <Log.h>
#ifdef LINUX
#include <Strings.h>
#endif

static int _GetHexValue(char Hex)
{
	int iHex = tolower(Hex);
	
	if(iHex >= '0' && iHex <= '9')
		return iHex - '0';
	
	if(iHex >= 'a' && iHex <= 'f')
		return 10 + iHex - 'a';
	
	return -1;
}


#ifdef LINUX
static int _HexStringToUINT32(char *String, uint32 *pdwValue)
{
	uint32 dwValue;
	int i, b;
	
	
	if(!String || !pdwValue)
		return 0;
	
	if(strlen(String) != 8)
		return 0;
	
	dwValue = 0;
	for(i=0;i<8;i++)
	{
		b = _GetHexValue(tolower(String[i]));
		if(b < 0)
			return 0;
		dwValue |= ((uint32)b) << (28 - 4 * i);
	}
	
	*pdwValue = dwValue;
	
	return 1;
}
#endif


int IP_MACFromString(char *MAC, uint8 bMAC[MAC_ADDR_SIZE])
{
	int i, bh, bl;
	
	
	if(!MAC || !bMAC)
		return 0;
	
	if(strlen(MAC) != 17)
		return 0;
	
	for(i=0;i<MAC_ADDR_SIZE;i++)
	{
		bh = _GetHexValue(MAC[3 * i]);
		bl = _GetHexValue(MAC[3 * i + 1]);
		
		if(bh < 0 || bl < 0)
			return 0;
		
		bMAC[i] = bh * 16 + bl;
		
		if(i < 5)
		{
			char Sep = MAC[3 * i + 2];
			
			if(Sep != ':' && Sep != '-')
				return 0;
		}
	}
	
	return 1;
}


/*
void IPInline(IP_ADDR_STRING *IPAddress, char *Buffer, int szBuffer)
{
	int lBuffer = 0;
	char *IP, *Netmask;
	
	
	Buffer[0] = 0;
	while(IPAddress)
	{
		IP = IPAddress->IpAddress.String;
		Netmask = IPAddress->IpMask.String;
		if(IP && Netmask && IP[0] && Netmask[0])
			lBuffer += snprintf(Buffer + lBuffer, szBuffer - lBuffer - 1, "%s/%s,", IP, Netmask);
		IPAddress = IPAddress->Next;
	}
	
	if(lBuffer > 0)
		Buffer[lBuffer - 1] = 0;
}


void DumpAdapter(PIP_ADAPTER_INFO pAdapter)
{
	char *HexCharset = "0123456789abcdef";
	char Buffer[1024];
	uint8 Byte;
	int i;
	
	
	LOG_DEBUG("ComboIndex:          %d\n", (int)pAdapter->ComboIndex);
	LOG_DEBUG("AdapterName:         %s\n", pAdapter->AdapterName);
	LOG_DEBUG("Description:         %s\n", pAdapter->Description);
	LOG_DEBUG("AddressLength:       %d\n", (int)pAdapter->AddressLength);
	LOG_DEBUG("Address:             ");
	for(i=0;i<pAdapter->AddressLength;i++)
	{
		Byte = (uint8)pAdapter->Address[i];
		
		if(i + 1 < pAdapter->AddressLength)
			LOG_DEBUG("%c%c:", HexCharset[Byte / 16], HexCharset[Byte % 16]);
		else
			LOG_DEBUG("%c%c", HexCharset[Byte / 16], HexCharset[Byte % 16]);
	}
	LOG_DEBUG("\n");
	
	LOG_DEBUG("Index:               %d\n", (int)pAdapter->Index);
	
	switch(pAdapter->Type)
	{
		case MIB_IF_TYPE_OTHER:
			LOG_DEBUG("Type:                OTHER\n");
			break;
		case MIB_IF_TYPE_ETHERNET:
			LOG_DEBUG("Type:                ETHERNET\n");
			break;
		case MIB_IF_TYPE_TOKENRING:
			LOG_DEBUG("Type:                TOKENRING\n");
			break;
		case MIB_IF_TYPE_FDDI:
			LOG_DEBUG("Type:                FDDI\n");
			break;
		case MIB_IF_TYPE_PPP:
			LOG_DEBUG("Type:                PPP\n");
			break;
		case MIB_IF_TYPE_LOOPBACK:
			LOG_DEBUG("Type:                LOOPBACK\n");
			break;
		case MIB_IF_TYPE_SLIP:
			LOG_DEBUG("Type:                SLIP\n");
			break;
		default:
			LOG_DEBUG("Type:                <unk>: %d\n", pAdapter->Type);
			break;
	}
	//LOG_DEBUG("Type:                %u\n", pAdapter->Type);
	
	LOG_DEBUG("DhcpEnabled:         %d\n", (int)pAdapter->DhcpEnabled);
	
	IPInline(pAdapter->CurrentIpAddress, Buffer, sizeof(Buffer));
	LOG_DEBUG("CurrentIpAddress:    %s\n", Buffer);
	IPInline(&pAdapter->IpAddressList, Buffer, sizeof(Buffer));
	LOG_DEBUG("IpAddressList:       %s\n", Buffer);
	IPInline(&pAdapter->GatewayList, Buffer, sizeof(Buffer));
	LOG_DEBUG("GatewayList:         %s\n", Buffer);
	IPInline(&pAdapter->DhcpServer, Buffer, sizeof(Buffer));
	LOG_DEBUG("DhcpServer:          %s\n", Buffer);
	
	//	IP address of the DHCP server for this adapter.
	//	A value of 255.255.255.255 indicates the DHCP server could not be reached, or is in the process of being reached.
	
	IPInline(&pAdapter->PrimaryWinsServer, Buffer, sizeof(Buffer));
	LOG_DEBUG("PrimaryWinsServer:   %s\n", Buffer);
	IPInline(&pAdapter->SecondaryWinsServer, Buffer, sizeof(Buffer));
	LOG_DEBUG("SecondaryWinsServer: %s\n", Buffer);
	
	LOG_DEBUG("HaveWins:            %d\n", (int)pAdapter->HaveWins);
	
	LOG_DEBUG("LeaseObtained:       %d\n", (int)pAdapter->LeaseObtained);
	LOG_DEBUG("LeaseExpires:        %d\n", (int)pAdapter->LeaseExpires);
	
	LOG_DEBUG("\n");
}
*/


void IP_FreeInterfaceTable(TInterfaceInfo *IPInfo, int szIPInfo)
{
	int i;
	
	
	if(!IPInfo || szIPInfo <= 0)
		return;
	
	for(i=0;i<szIPInfo;i++)
	{
		if(IPInfo[i].Name)
			free(IPInfo[i].Name);
		
		if(IPInfo[i].Description)
			free(IPInfo[i].Description);
	}
	
	free(IPInfo);
}


int IP_GetInterfaceTable(TInterfaceInfo **pIPInfo, int *pszIPInfo)
{
#ifdef WIN32
	PIP_ADAPTER_INFO pAdapterInfo;
	PIP_ADAPTER_INFO pAdapter = NULL;
	ULONG ulOutBufLen;
	DWORD dwRetVal = 0;
	TInterfaceInfo *IPInfo = NULL;
	int szIPInfo = 0;
	
	
	if(!pIPInfo || !pszIPInfo)
		return 0;
	
	pAdapterInfo = (IP_ADAPTER_INFO*)malloc(sizeof(IP_ADAPTER_INFO));
	memset(pAdapterInfo, 0, sizeof(IP_ADAPTER_INFO));
	
	// make an initial call to GetAdaptersInfo to get
	// the necessary size into the ulOutBufLen variable
	ulOutBufLen = sizeof(IP_ADAPTER_INFO);
	if(GetAdaptersInfo(pAdapterInfo, &ulOutBufLen) == ERROR_BUFFER_OVERFLOW)
	{
		free(pAdapterInfo);
		pAdapterInfo = (IP_ADAPTER_INFO*)malloc(ulOutBufLen);
		memset(pAdapterInfo, 0, ulOutBufLen);
	}
	
	dwRetVal = GetAdaptersInfo(pAdapterInfo, &ulOutBufLen);
	if(dwRetVal == ERROR_SUCCESS)
	{
		IP_ADDR_STRING *IPList;
		char *IP, *Netmask;
		
		
		pAdapter = pAdapterInfo;
		
		while(pAdapter)
		{
			//DumpAdapter(pAdapter);
			
			// skip non ethernet adapter
			if(pAdapter->Type != MIB_IF_TYPE_ETHERNET)
			{
				pAdapter = pAdapter->Next;
				continue;
			}
			
			IPList = &pAdapter->IpAddressList;
			
			while(IPList)
			{
				IP = IPList->IpAddress.String;
				Netmask = IPList->IpMask.String;
				
				IPInfo = realloc(IPInfo, (szIPInfo + 1) * sizeof(TInterfaceInfo));
				memset(&IPInfo[szIPInfo], 0, sizeof(TInterfaceInfo));
				IPInfo[szIPInfo].Name = strdup(pAdapter->AdapterName);
				IPInfo[szIPInfo].Description = strdup(pAdapter->Description);
				IPInfo[szIPInfo].dwIP = inet_addr(IP);
				IPInfo[szIPInfo].dwNetmask = inet_addr(Netmask);
				if(pAdapter->AddressLength == MAC_ADDR_SIZE)
					memcpy(&IPInfo[szIPInfo].bMAC, pAdapter->Address, MAC_ADDR_SIZE);
				szIPInfo++;
				
				IPList = IPList->Next;
			}
			
			pAdapter = pAdapter->Next;
		}
	}
	else
	{
		LPVOID lpMsgBuf;
		
		if(FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, dwRetVal, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPTSTR)&lpMsgBuf, 0, NULL))
			LOG_DEBUG("error: GetAdaptersInfo(): %s\n", (char*)lpMsgBuf);
		LocalFree(lpMsgBuf);
	}
	
	free(pAdapterInfo);
	
	*pIPInfo = IPInfo;
	*pszIPInfo = szIPInfo;
	
	return 1;
	
#elif defined(LINUX)
	int Socket;
	struct ifconf IfConf;
	struct ifreq IfReq;
	struct sockaddr_in *pAddr;
	int i, Success = 0;
	uint32 dwIP, dwNetmask;
	uint8 bMAC[MAC_ADDR_SIZE];
	TInterfaceInfo *IPInfo = NULL;
	int szIPInfo = 0;
	
	
	memset(&IfReq, 0, sizeof(struct ifreq));
	memset(&IfConf, 0, sizeof(struct ifconf));
	
	Socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if(Socket == -1)
	{
		LOG_DEBUG("error: socket()\n");
		return 0;
	}
	
	if(ioctl(Socket, SIOCGIFCONF, &IfConf) == -1)
	{
		LOG_DEBUG("error: ioctl(SIOCGIFCONF)\n");
		goto _end_;
	}
	
	IfConf.ifc_buf = (char*)malloc(sizeof(struct ifconf) * IfConf.ifc_len);
	
	if(ioctl(Socket, SIOCGIFCONF, &IfConf) == -1)
	{
		LOG_DEBUG("error: ioctl(SIOCGIFCONF)\n");
		goto _end_;
	}
	
	for(i=0;i<(IfConf.ifc_len / sizeof(struct ifreq));i++)
	{
		// ip address
		strcpy(IfReq.ifr_name, IfConf.ifc_req[i].ifr_name);
		
		if(ioctl(Socket, SIOCGIFADDR, &IfReq) == -1)
		{
			LOG_DEBUG("error: ioctl(SIOCGIFADDR)\n");
			continue;
		}
		
		pAddr = (struct sockaddr_in*)&IfReq.ifr_addr;
		dwIP = pAddr->sin_addr.s_addr;
		//printf("%s %s", IfReq.ifr_name, inet_ntoa(sock->sin_addr));
		
		/*
		// broadcast
		if(ioctl(Socket, SIOCGIFBRDADDR, &IfReq) == -1)
		{
			perror("ioctl");
		}
		pAddr = (struct sockaddr_in *) &IfReq.ifr_broadaddr;
		printf(" %s", inet_ntoa(sock->sin_addr));
		*/
		
		// netmask
		if(ioctl(Socket, SIOCGIFNETMASK, &IfReq) == -1)
		{
			LOG_DEBUG("error: ioctl(SIOCGIFNETMASK)\n");
			continue;
		}
		pAddr = (struct sockaddr_in *) &IfReq.ifr_netmask;
		dwNetmask = pAddr->sin_addr.s_addr;
		//printf(" %s ", inet_ntoa(sock->sin_addr));
		
		// hw_addr
		if(ioctl(Socket, SIOCGIFHWADDR, &IfReq) == -1)
		{
			LOG_DEBUG("error: ioctl(SIOCGIFHWADDR)\n");
			continue;
		}
		memcpy(bMAC, IfReq.ifr_hwaddr.sa_data, MAC_ADDR_SIZE);
		
		/*
		for(j=0 ; j<MAC_ADDR_SIZE ; j++)
			printf("%2.2X:",IfReq.ifr_hwaddr.sa_data[j]& 0xFF);
		*/
		
		/*
		// show tx/rx queue len
		if (ioctl(Socket, SIOCGIFTXQLEN, &IfReq) == -1)
		{
			perror("ioctl");
		}
		printf(" %d\n", IfReq.ifr_qlen);
		*/
		
		IPInfo = realloc(IPInfo, (szIPInfo + 1) * sizeof(TInterfaceInfo));
		memset(&IPInfo[szIPInfo], 0, sizeof(TInterfaceInfo));
		IPInfo[szIPInfo].Name = strdup(IfReq.ifr_name);
		IPInfo[szIPInfo].Description = NULL;		// not for linux
		IPInfo[szIPInfo].dwIP = dwIP;
		IPInfo[szIPInfo].dwNetmask = dwNetmask;
		memcpy(&IPInfo[szIPInfo].bMAC, bMAC, MAC_ADDR_SIZE);
		szIPInfo++;
	}
	
	Success = 1;
	
_end_:
	if(Socket)
		close(Socket);
	
	if(IfConf.ifc_buf)
		free(IfConf.ifc_buf);
	
	if(Success)
	{
		*pIPInfo = IPInfo;
		*pszIPInfo = szIPInfo;
	}
	else
		return 0;
	
	return 1;
#endif
	
	return 0;
}


int IP_GetRouteTable(TRouteInfo **pRouteInfo, int *pszRouteInfo)
{
#if defined(WIN32)
	PMIB_IPFORWARDTABLE pIpForwardTable;
	DWORD dwSize = 0, dwRetVal = 0;
	TRouteInfo *RouteInfo = NULL;
	int i, szRouteInfo = 0;
	
	
	if(!pRouteInfo || !pszRouteInfo)
		return 0;
	
	pIpForwardTable = (MIB_IPFORWARDTABLE*)malloc(sizeof(MIB_IPFORWARDTABLE));
	if(GetIpForwardTable(pIpForwardTable, &dwSize, 0) == ERROR_INSUFFICIENT_BUFFER)
	{
		free(pIpForwardTable);
		pIpForwardTable = (MIB_IPFORWARDTABLE*)malloc(dwSize);
	}
	
	dwRetVal = GetIpForwardTable(pIpForwardTable, &dwSize, 0);
	if(dwRetVal == NO_ERROR)
	{
		//char TmpBuf[20];
		
		//LOG_DEBUG("dwNumEntries: %d\n", (int)pIpForwardTable->dwNumEntries);
		for(i=0;i<pIpForwardTable->dwNumEntries;i++)
		{
			RouteInfo = realloc(RouteInfo, (szRouteInfo + 1) * sizeof(TRouteInfo));
			memset(&RouteInfo[szRouteInfo], 0, sizeof(TRouteInfo));
			RouteInfo[szRouteInfo].dwDestination = pIpForwardTable->table[i].dwForwardDest;
			RouteInfo[szRouteInfo].dwGateway = pIpForwardTable->table[i].dwForwardNextHop;
			RouteInfo[szRouteInfo].dwNetmask = pIpForwardTable->table[i].dwForwardMask;
			szRouteInfo++;
			
			/*
			LOG_DEBUG("(%d)\n", i);
			
			LOG_DEBUG("dwForwardDest: %s\n", Net_DwordToIP(pIpForwardTable->table[i].dwForwardDest, TmpBuf));
			LOG_DEBUG("dwForwardMask: %s\n", Net_DwordToIP(pIpForwardTable->table[i].dwForwardMask, TmpBuf));
			LOG_DEBUG("dwForwardPolicy: %ld\n", pIpForwardTable->table[i].dwForwardPolicy);
			LOG_DEBUG("dwForwardNextHop: %s\n", Net_DwordToIP(pIpForwardTable->table[i].dwForwardNextHop, TmpBuf));
			LOG_DEBUG("dwForwardIfIndex: %ld\n", pIpForwardTable->table[i].dwForwardIfIndex);
			LOG_DEBUG("dwForwardType: %ld\n", pIpForwardTable->table[i].dwForwardType);
			LOG_DEBUG("dwForwardProto: %ld\n", pIpForwardTable->table[i].dwForwardProto);
			LOG_DEBUG("dwForwardAge: %ld\n", pIpForwardTable->table[i].dwForwardAge);
			LOG_DEBUG("dwForwardNextHopAS: %ld\n", pIpForwardTable->table[i].dwForwardNextHopAS);
			LOG_DEBUG("dwForwardMetric1: %ld\n", pIpForwardTable->table[i].dwForwardMetric1);
			*/
			
			/*
			LOG_DEBUG("dwForwardMetric2: %ld\n", pIpForwardTable->table[i].dwForwardMetric2);
			LOG_DEBUG("dwForwardMetric3: %ld\n", pIpForwardTable->table[i].dwForwardMetric3);
			LOG_DEBUG("dwForwardMetric4: %ld\n", pIpForwardTable->table[i].dwForwardMetric4);
			LOG_DEBUG("dwForwardMetric5: %ld\n", pIpForwardTable->table[i].dwForwardMetric5);
			*/
		}
	}
	else
	{
		LPVOID lpMsgBuf;
		
		if(FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, dwRetVal, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPTSTR)&lpMsgBuf, 0, NULL))
			LOG_DEBUG("error: GetIpForwardTable(): %s\n", (char*)lpMsgBuf);
		LocalFree(lpMsgBuf);
	}
	
	if(pIpForwardTable)
		free(pIpForwardTable);
	
	// on windows, we must reverse the table
	{
		TRouteInfo Tmp;
		
		for(i=0;i<szRouteInfo/2;i++)
		{
			memcpy(&Tmp, &RouteInfo[i], sizeof(TRouteInfo));
			memcpy(&RouteInfo[i], &RouteInfo[szRouteInfo - i - 1], sizeof(TRouteInfo));
			memcpy(&RouteInfo[szRouteInfo - i - 1], &Tmp, sizeof(TRouteInfo));
		}
	}
	
	*pRouteInfo = RouteInfo;
	*pszRouteInfo = szRouteInfo;
	
	return 1;
	
#elif defined(LINUX)
#define ROUTE_FILE	"/proc/net/route"
	FILE *File = NULL;
	char Line[256], Destination[12], Gateway[12], Netmask[12];
	int Result;
	uint32 dwDestination, dwGateway, dwNetmask;
	TRouteInfo *RouteInfo = NULL;
	int szRouteInfo = 0;
	
	
	if(!pRouteInfo || !pszRouteInfo)
		return 0;
	
	File = fopen(ROUTE_FILE, "r");
	if(!File)
	{
		LOG_DEBUG("error: opening file '%s'\n", ROUTE_FILE);
		return 0;
	}
	
	// skip first line
	fgets(Line, sizeof(Line) - 1, File);
	
	while(!feof(File))
	{
		Line[0] = 0;
		fgets(Line, sizeof(Line) - 1, File);
		String_Trim(Line, 0);
		
		if(!Line[0])
			continue;
		
		//	eth0    00000A0A        00000000        0001    0       0       0       0000FFFF        0       0       0
		Result = sscanf(Line, "%*s %s %s %*s %*s %*s %*s %s %*s %*s %*s", Destination, Gateway, Netmask);
		if(Result != 3)
			continue;
		
		if(!_HexStringToUINT32(Destination, &dwDestination))
			continue;
		
		if(!_HexStringToUINT32(Gateway, &dwGateway))
			continue;
		
		if(!_HexStringToUINT32(Netmask, &dwNetmask))
			continue;
		
		RouteInfo = realloc(RouteInfo, (szRouteInfo + 1) * sizeof(TRouteInfo));
		memset(&RouteInfo[szRouteInfo], 0, sizeof(TRouteInfo));
		RouteInfo[szRouteInfo].dwDestination = dwDestination;
		RouteInfo[szRouteInfo].dwGateway = dwGateway;
		RouteInfo[szRouteInfo].dwNetmask = dwNetmask;
		szRouteInfo++;
	}
	fclose(File);
	
	*pRouteInfo = RouteInfo;
	*pszRouteInfo = szRouteInfo;
	
	return 1;
	
#endif
	
	return 0;
}


int IP_GetARPTable(TARPInfo **pARPInfo, int *pszARPInfo)
{
#if defined(LINUX)
#define ARP_FILE	"/proc/net/arp"
	FILE *File = NULL;
	char Line[256], IP[16], MAC[18];
	int Result;
	uint32 dwIP;
	uint8 bMAC[MAC_ADDR_SIZE];
	TARPInfo *ARPInfo = NULL;
	int szARPInfo = 0;
	
	
	if(!pARPInfo || !pszARPInfo)
		return 0;
	
	File = fopen(ARP_FILE, "r");
	if(!File)
	{
		LOG_DEBUG("error: opening file '%s'\n", ARP_FILE);
		return 0;
	}
	
	// skip first line
	fgets(Line, sizeof(Line) - 1, File);
	
	while(!feof(File))
	{
		Line[0] = 0;
		fgets(Line, sizeof(Line) - 1, File);
		String_Trim(Line, 0);
		
		if(!Line[0])
			continue;
		
		//	10.10.2.1        0x1         0x2         00:17:31:DB:A9:9F     *        eth0
		Result = sscanf(Line, "%s %*s %*s %s %*s %*s", IP, MAC);
		if(Result != 2)
			continue;
		
		if(!Net_GetHostIP(IP, &dwIP))
			continue;
		
		if(!IP_MACFromString(MAC, bMAC))
			continue;
		
		ARPInfo = realloc(ARPInfo, (szARPInfo + 1) * sizeof(TARPInfo));
		memset(&ARPInfo[szARPInfo], 0, sizeof(TARPInfo));
		ARPInfo[szARPInfo].dwIP = dwIP;
		memcpy(&ARPInfo[szARPInfo].bMAC, bMAC, MAC_ADDR_SIZE);
		szARPInfo++;
	}
	fclose(File);
	
	*pARPInfo = ARPInfo;
	*pszARPInfo = szARPInfo;
	
	return 1;
	
#elif defined(WIN32)
	
	PMIB_IPNETTABLE IpNetTable = NULL;
	DWORD dwSize = 0, dwRetVal = 0, dwResult;
	TARPInfo *ARPInfo = NULL;
	int i, szARPInfo = 0;
	
	
	if(!pARPInfo || !pszARPInfo)
		return 0;
	
	dwResult = GetIpNetTable(NULL, &dwSize, 0);
	if(dwResult == ERROR_INSUFFICIENT_BUFFER)
		IpNetTable = (MIB_IPNETTABLE *)malloc(dwSize);
	
	dwRetVal = GetIpNetTable(IpNetTable, &dwSize, 0);
	if(dwRetVal == NO_ERROR)
	{
		for(i=0;i<IpNetTable->dwNumEntries;i++)
		{
			// we keep only mac address
			if(IpNetTable->table[i].dwPhysAddrLen != MAC_ADDR_SIZE)
				continue;
			
			ARPInfo = realloc(ARPInfo, (szARPInfo + 1) * sizeof(TARPInfo));
			memset(&ARPInfo[szARPInfo], 0, sizeof(TARPInfo));
			ARPInfo[szARPInfo].dwIP = IpNetTable->table[i].dwAddr;
			memcpy(&ARPInfo[szARPInfo].bMAC, IpNetTable->table[i].bPhysAddr, MAC_ADDR_SIZE);
			szARPInfo++;
		}
	}
	else
	{
		LPVOID lpMsgBuf;
		
		if(FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, dwRetVal, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPTSTR)&lpMsgBuf, 0, NULL))
			LOG_DEBUG("error: GetIpNetTable(): %s\n", (char*)lpMsgBuf);
		LocalFree(lpMsgBuf);
	}
	
	if(IpNetTable)
		free(IpNetTable);
	
	*pARPInfo = ARPInfo;
	*pszARPInfo = szARPInfo;
	
	return 1;
	
#endif
	
	return 0;
}


char * IP_MACToString(uint8 MAC[MAC_ADDR_SIZE], char *TmpBuf)
{
	char *HexCharset = "0123456789abcdef";
	
	
	if(!MAC || !TmpBuf)
		return 0;
	
	TmpBuf[ 0] = HexCharset[MAC[0] / 16];
	TmpBuf[ 1] = HexCharset[MAC[0] % 16];
	TmpBuf[ 2] = ':';
	TmpBuf[ 3] = HexCharset[MAC[1] / 16];
	TmpBuf[ 4] = HexCharset[MAC[1] % 16];
	TmpBuf[ 5] = ':';
	TmpBuf[ 6] = HexCharset[MAC[2] / 16];
	TmpBuf[ 7] = HexCharset[MAC[2] % 16];
	TmpBuf[ 8] = ':';
	TmpBuf[ 9] = HexCharset[MAC[3] / 16];
	TmpBuf[10] = HexCharset[MAC[3] % 16];
	TmpBuf[11] = ':';
	TmpBuf[12] = HexCharset[MAC[4] / 16];
	TmpBuf[13] = HexCharset[MAC[4] % 16];
	TmpBuf[14] = ':';
	TmpBuf[15] = HexCharset[MAC[5] / 16];
	TmpBuf[16] = HexCharset[MAC[5] % 16];
	TmpBuf[17] = 0;
	
	return TmpBuf;
}


static void IP_DestroyInterface(TInterfaceInfo *Interface)
{
	if(Interface)
	{
		if(Interface->Name)
			free(Interface->Name);
		if(Interface->Description)
			free(Interface->Description);
		free(Interface);
	}
}


static TInterfaceInfo *IP_GetDefaultInterface(void)
{
	TInterfaceInfo *IPInfo, *pIPInfo;
	int i, lIPInfo;
	uint32 dwGatewayIP = 0;
	TInterfaceInfo *DefaultInterface = NULL;
	
	
	if(!IP_GetInterfaceTable(&IPInfo, &lIPInfo))
	{
		LOG_DEBUG("error: IP_GetInterfaceTable()\n");
		return NULL;
	}
	
	dwGatewayIP = IP_GetDefaultGateway();
	if(!dwGatewayIP)
	{
		LOG_DEBUG("error: IP_GetDefaultGateway()\n");
		IP_FreeInterfaceTable(IPInfo, lIPInfo);
		return NULL;
	}
	
	for(i=0;i<lIPInfo;i++)
	{
		pIPInfo = &IPInfo[i];
		
		if(pIPInfo->dwIP && pIPInfo->dwNetmask && (pIPInfo->dwIP & pIPInfo->dwNetmask) == (dwGatewayIP & pIPInfo->dwNetmask))
		{
			//dwIP = pIPInfo->dwIP;
			DefaultInterface = malloc(sizeof(TInterfaceInfo));
			memcpy(DefaultInterface, pIPInfo, sizeof(TInterfaceInfo));
			DefaultInterface->Name = strdup(pIPInfo->Name);
			if(pIPInfo->Description)
				DefaultInterface->Description = strdup(pIPInfo->Description);
			
			//LOG_DEBUG("default interface: %s (desc:%s), ip: %s\n", pIPInfo->Name, (pIPInfo->Description)?pIPInfo->Description:"", Net_DwordToIP(dwIP, TmpBuf));
			break;
		}
	}
	
	IP_FreeInterfaceTable(IPInfo, lIPInfo);
	
	return DefaultInterface;
}


uint32 IP_GetDefaultIPAddress(void)
{
	TInterfaceInfo *Interface;
	uint32 dwIP = 0;
	
	Interface = IP_GetDefaultInterface();
	if(Interface)
	{
		dwIP = Interface->dwIP;
		IP_DestroyInterface(Interface);
	}
	
	return dwIP;
}


int IP_GetDefaultInterfaceParams(char *Name, int szName, uint32 *pdwIP, uint32 *pdwNetmask, uint8 bMAC[MAC_ADDR_SIZE])
{
	TInterfaceInfo *Interface;
	int Result = 0;
	
	Interface = IP_GetDefaultInterface();
	if(Interface)
	{
		if(Name)
			snprintf(Name, szName - 1, "%s", Interface->Name);
		if(pdwIP)
			*pdwIP = Interface->dwIP;
		if(pdwNetmask)
			*pdwNetmask = Interface->dwNetmask;
		if(bMAC)
			memcpy(bMAC, Interface->bMAC, MAC_ADDR_SIZE);
		
		IP_DestroyInterface(Interface);
		
		Result = 1;
	}
	
	return Result;
}


uint32 IP_GetDefaultGateway(void)
{
	TRouteInfo *RouteInfo, *pRouteInfo;
	int i, lRouteInfo;
	uint32 dwIP = 0;
	
	
	if(!IP_GetRouteTable(&RouteInfo, &lRouteInfo))
	{
		LOG_DEBUG("error: IP_GetRouteTable()\n");
		return 0;
	}
	
	for(i=0;i<lRouteInfo;i++)
	{
		pRouteInfo = &RouteInfo[i];
		
		if(!pRouteInfo->dwDestination && !pRouteInfo->dwNetmask && pRouteInfo->dwGateway)
		{
			// find corresponding ip address
			dwIP = pRouteInfo->dwGateway;
			break;
		}
	}
	
	free(RouteInfo);
	
	return dwIP;
}
