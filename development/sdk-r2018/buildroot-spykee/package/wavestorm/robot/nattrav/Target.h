

#ifndef _INC_TARGET_H_
#define _INC_TARGET_H_


#include <Comm.h>
#include <Types.h>
//#include <Request.h>


#define SALT_SIZE 12


typedef struct
{
	uint8 Type;

	uint32	Status;
	uint32 TimeOfLastEvent;
	uint32 TimeOfLastHello;
	//uint32 TimeoutCounter;

	char * Login;
	char * Password;
	char * Service;
	char * Domain;
	uint8 Salt[SALT_SIZE];
	int UID;

	uint32	dwCBIP;
	
	int UDPSocket;
	int TCPSocket;
	int UDPPort;
	int TCPPort;

} T_Target;




T_Target * Target_Open();
int Target_Setup(T_Target * pTarget, uint8 Type, char * Login, char * Service, char * Domain, char * Password, char * CBHostName, int TCPPort, int UDPPort, int * Error);
int Target_Loop(T_Target * pTarget, int * Error);
int Target_Close(T_Target * pTarget);





#endif
