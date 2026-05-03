

#ifndef _INC_NATTRAVCLIENT_H_
#define _INC_NATTRAVCLIENT_H_

#include <Types.h>
#include <Target.h>
#include <Traversal.h>
#include <PortForwarding.h>


// error codes
#define ERROR_NONE                   0
#define ERROR_SERVER_NAME            1
#define ERROR_COMM                   3
#define ERROR_INVALID_CREDENTIALS    4
#define ERROR_TARGET_NOT_AVAILABLE   5
#define ERROR_TIMEOUT_CB             6
#define ERROR_CANNOT_CONNECT         7
#define ERROR_TARGET_NOT_FOUND       8
#define ERROR_PARAMETER             10
#define ERROR_MISSING_INFO          11
#define ERROR_TARGET                12
#define ERROR_PORT_FWD              13
#define ERROR_TRAVERSAL             14
#define ERROR_OTHER                 20
#define ERROR_FAILURE               21

// type
#define TYPE_NONE         0
#define TYPE_TARGET       1
#define TYPE_INITIATOR    2


typedef struct
{
	uint8 Status;

	T_Target * pTarget;
	T_Traversal * pTraversal;
	T_PortForwarding * pPortFwd;

	int CBSocket;
	int ConnectedSocket;

	// parameters for target setup
	uint8 Type;
	char * Login;
	char * Password;
	char * Service;
	char * Domain;
	char * CBHostName;
	uint32 CBIP;
	int TCPPort;
	int UDPPort;

	// parameters for traversal setup
	uint32 dwLocalIP;
	uint16 wLocalPort;
	int szConnectSocket;

	// Parameters for port forwarding
	uint16 NATFwdPort;
	uint16 LocalFwdPort;

} T_NatTravClient;


T_NatTravClient * NatTravClient_Open();
int NatTravClient_SetParameter(T_NatTravClient * pNatTravClient, char * Name, char * Value, int * Error);
int NatTravClient_Loop(T_NatTravClient * pNatTravClient, int * Error, int * Socket);
int NatTravClient_Close(T_NatTravClient * pNatTravClient);


#endif

