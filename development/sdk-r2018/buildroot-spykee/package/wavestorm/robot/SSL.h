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

#ifndef _INC_SSL_H_
#define _INC_SSL_H_

#include <openssl/ssl.h>

typedef struct
{
	char *	CACertFile;
	char *	CertFile;
	char *	PrivateKeyFile;
	char *	DHFile;
	char *	Ciphers;
	SSL_CTX*SSL_Ctx;
	SSL *	SSL_Session;
	int		FD;
	
}TSSLClient;


typedef struct
{
	char *	CACertFile;
	char *	CertFile;
	char *	PrivateKeyFile;
	char *	DHFile;
	char *	Ciphers;
	SSL_CTX*SSL_Ctx;
	SSL *	SSL_Session;
	int		FD;
	
}TSSLServer;


void	SSL_Init(void);

void		SSL_Client_Close(TSSLClient *Client);
TSSLClient *SSL_Client_Open(char *CertFile, char *PrivateKeyFile, char *CACertFile, char *Ciphers);
int			SSL_Client_SetFD(TSSLClient *Client, int FD);
int			SSL_Client_Connect(TSSLClient *Client);


void		SSL_Server_Close(TSSLServer *Server);
TSSLServer *SSL_Server_Open(char *CertFile, char *PrivateKeyFile, char *CACertFile, char *DHFile, char *Ciphers);
int			SSL_Server_SetFD(TSSLServer *Server, int FD);
int			SSL_Server_Accept(TSSLServer *Server);
void		SSL_Server_CloseSession(TSSLServer *Server);

#endif
