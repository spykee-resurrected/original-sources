#ifndef _INC_IP_HELPERS_H_
#define _INC_IP_HELPERS_H_

#include <Types.h>

#define MAC_ADDR_SIZE	6

typedef struct
{
	char *	Name;
	char *	Description;		// not available on linux
	uint32	dwIP;
	uint32	dwNetmask;
	uint8	bMAC[MAC_ADDR_SIZE];
	
}TInterfaceInfo;

typedef struct
{
	uint32	dwDestination;
	uint32	dwGateway;
	uint32	dwNetmask;
	
}TRouteInfo;

typedef struct
{
	uint32	dwIP;
	uint8	bMAC[MAC_ADDR_SIZE];
	
}TARPInfo;


#define	IP_GetNetworkAddress(dwIP, dwNetmask)	(dwIP & dwNetmask)
#define	IP_GetBroadcastAddress(dwIP, dwNetmask)	(dwIP | (~dwNetmask))

int		IP_GetInterfaceTable(TInterfaceInfo **pIPInfo, int *pszIPInfo);
void	IP_FreeInterfaceTable(TInterfaceInfo *IPInfo, int szIPInfo);

int		IP_GetRouteTable(TRouteInfo **pRouteInfo, int *pszRouteInfo);
int		IP_GetARPTable(TARPInfo **pARPInfo, int *pszARPInfo);

char *	IP_MACToString(uint8 MAC[MAC_ADDR_SIZE], char *TmpBuf);
int		IP_MACFromString(char *MAC, uint8 bMAC[MAC_ADDR_SIZE]);

// high level functions
int		IP_GetDefaultInterfaceParams(char *Name, int szName, uint32 *pdwIP, uint32 *pdwNetmask, uint8 bMAC[MAC_ADDR_SIZE]);
uint32	IP_GetDefaultIPAddress(void);
uint32	IP_GetDefaultGateway(void);

#endif
