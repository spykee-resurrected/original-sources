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

#ifdef WIN32
#include <windows.h>
#include <winsock2.h>
#endif

#include <openssl/ssl.h>
#include <openssl/rand.h>
#include <openssl/err.h>

#include <SSL.h>
#include <NetHelpers.h>
#include <Log.h>
#include <Strings.h>


static DH *_LoadDHParam(char *DHFile)
{
	DH *DHData = NULL;
	BIO *Bio;
	
	
	Bio = BIO_new_file(DHFile, "r");
	if(!Bio)
		return NULL;
	
	DHData = PEM_read_bio_DHparams(Bio, NULL, NULL, NULL);
	
	if(Bio)
		BIO_free(Bio);
	
	return DHData;
}


static void _InitPRNG(void)
{
#ifdef WIN32
	RAND_screen();
#endif
	
#ifdef LINUX
	RAND_load_file("/dev/urandom", 1024);
#endif
	
	if(!RAND_status())
	{
		fprintf(stderr, "warning: not enough data for seeding the PRNG\n");
	}
}


static void _InfoCallback(const SSL *SSL, int Where, int Error)
{
	char *State = NULL, *Op;
	
	
	if(Where & SSL_ST_CONNECT)
		State = "connect";
	else if(Where & SSL_ST_ACCEPT)
		State = "accept";
	else
		State = "";
	
	if(Where & SSL_CB_READ)
		Op = "read";
	else if(Where & SSL_CB_WRITE)
		Op = "write";
	else if(Where & SSL_CB_EXIT)
		Op = "exit";
	else
		Op = "undefined";
	
	if(Where & SSL_CB_LOOP)
	{
		LOG_DEBUG("ssl-info [%s][%s]: %s\n", State, Op, SSL_state_string_long(SSL));
	}
	else if(Where & SSL_CB_ALERT)
	{
		LOG_DEBUG("ssl-alert [%s][%s]: %s: %s\n", State, Op, SSL_alert_type_string_long(Error), SSL_alert_desc_string_long(Error));
	}
}


/*
static void _InfoCallbackAlt(const SSL *SSL, int Where, int Error)
{
	char *State = NULL, *Op;
	
	
	if(Where & SSL_ST_CONNECT)
		State = "connect";
	else if(Where & SSL_ST_ACCEPT)
		State = "accept";
	else
		State = "";
	
	if(Where & SSL_CB_READ)
		Op = "read";
	else if(Where & SSL_CB_WRITE)
		Op = "write";
	else if(Where & SSL_CB_EXIT)
		Op = "exit";
	else
		Op = "undefined";
	
	if(Where & SSL_CB_LOOP)
	{
		LOG_DEBUG("ssl-info [%s][%s]: %s\n", State, Op, SSL_state_string_long(SSL));
	}
	else if(Where & SSL_CB_ALERT)
	{
		LOG_DEBUG("ssl-alert [%s][%s]: %s: %s\n", State, Op, SSL_alert_type_string_long(Error), SSL_alert_desc_string_long(Error));
	}
	LOG_DEBUG("sleeping...\n");
	Time_Sleep(2000);
	LOG_DEBUG("waking up...\n");
}
*/


static void _MsgCallback(int IsSent, int Version, int ContentType, const void *Buffer, size_t szBuffer, SSL *SSL, void *Arg)
{
	char *MessageDirection[] = {"received", "sent"};
	char Type[64];
	
	
	switch(ContentType)
	{
		case 20:
			snprintf(Type, sizeof(Type), "change cipher spec");
			break;
		case 21:
			snprintf(Type, sizeof(Type), "alert");
			break;
		case 22:
			snprintf(Type, sizeof(Type), "handshake");
			break;
		default:
			snprintf(Type, sizeof(Type), "unknown %04d", ContentType);
			break;
	}
	
	LOG_DEBUG("ssl-msg [%s][v%04x][%s][%s]\n", MessageDirection[IsSent], Version, Type, SSL_state_string_long(SSL));
}


static int _VerifyCallback(int Ok, X509_STORE_CTX *Ctx)
{
	char *Subject, Buffer[512];
	
	
	Subject = X509_NAME_oneline(X509_get_subject_name(Ctx->current_cert), Buffer, sizeof(Buffer) - 1);
	if(!Ok)
	{
		switch(Ctx->error)
		{
			case X509_V_ERR_CERT_NOT_YET_VALID:
				LOG_DEBUG("ssl-verify: X509_V_ERR_CERT_NOT_YET_VALID\n");
				Ok = 1;	// accept not yet valid certificate
				break;
			
			case X509_V_ERR_CERT_HAS_EXPIRED:
				LOG_DEBUG("ssl-verify: X509_V_ERR_CERT_HAS_EXPIRED\n");
				Ok = 1;	// accept expired certificate
				break;
			
			case X509_V_ERR_DEPTH_ZERO_SELF_SIGNED_CERT:
				LOG_DEBUG("ssl-verify: X509_V_ERR_DEPTH_ZERO_SELF_SIGNED_CERT\n");
				Ok = 1;
				break;
			
			default:
				LOG_DEBUG("ssl-verify: unhandled error '%d'\n", Ctx->error);
				break;
		}
	}
	
	return Ok;
}


static char *_ErrorString(int ID)
{
	switch(ID)
	{
		case SSL_ERROR_NONE:
			return "SSL_ERROR_NONE";
		case SSL_ERROR_SSL:
			return "SSL_ERROR_SSL";
		case SSL_ERROR_WANT_READ:
			return "SSL_ERROR_WANT_READ";
		case SSL_ERROR_WANT_WRITE:
			return "SSL_ERROR_WANT_WRITE";
		case SSL_ERROR_WANT_X509_LOOKUP:
			return "SSL_ERROR_WANT_X509_LOOKUP";
		case SSL_ERROR_SYSCALL:
			return "SSL_ERROR_SYSCALL";
		case SSL_ERROR_ZERO_RETURN:
			return "SSL_ERROR_ZERO_RETURN";
		case SSL_ERROR_WANT_CONNECT:
			return "SSL_ERROR_WANT_CONNECT";
		case SSL_ERROR_WANT_ACCEPT:
			return "SSL_ERROR_WANT_ACCEPT";
		default:
			return "SSL_ERROR_UNK";
	}
}


void SSL_Init(void)
{
	SSL_library_init();
	ERR_clear_error();
	SSL_load_error_strings();
	OpenSSL_add_all_algorithms();
	
	_InitPRNG();
}


void SSL_Client_Close(TSSLClient *Client)
{
	if(Client)
	{
		if(Client->CACertFile)
			free(Client->CACertFile);
		
		if(Client->CertFile)
			free(Client->CertFile);
		
		if(Client->PrivateKeyFile)
			free(Client->PrivateKeyFile);
		
		if(Client->Ciphers)
			free(Client->Ciphers);
		
		if(Client->SSL_Session)
		{
			SSL_set_shutdown(Client->SSL_Session, SSL_SENT_SHUTDOWN|SSL_RECEIVED_SHUTDOWN);
			SSL_free(Client->SSL_Session);
		}
		
		if(Client->SSL_Ctx)
			SSL_CTX_free(Client->SSL_Ctx);
		
		free(Client);
	}
}


TSSLClient *SSL_Client_Open(char *CertFile, char *PrivateKeyFile, char *CACertFile, char *Ciphers)
{
	TSSLClient *Client = NULL;
	int Success = 0;
	
	
	if(!Ciphers && !CACertFile)
	{
		LOG_DEBUG("error: invalid arguments\n");
		return NULL;
	}
	
	Client = malloc(sizeof(TSSLClient));
	memset(Client, 0, sizeof(TSSLClient));
	
	Client->FD = -1;
	Client->CACertFile = String_Duplicate(CACertFile, 0);
	Client->CertFile = String_Duplicate(CertFile, 0);
	Client->PrivateKeyFile = String_Duplicate(PrivateKeyFile, 0);
	Client->Ciphers = String_Duplicate(Ciphers, 0);
	
	Client->SSL_Ctx = SSL_CTX_new(SSLv23_client_method());
	if(!Client->SSL_Ctx)
	{
		LOG_DEBUG("error: SSL_CTX_new()\n");
		ERR_print_errors_fp(stderr);
		goto _end_;
	}
	
	if(CertFile && PrivateKeyFile)
	{
		if(!SSL_CTX_use_certificate_chain_file(Client->SSL_Ctx, Client->CertFile))
		{
			LOG_DEBUG("error: loading file '%s'\n", Client->CertFile);
			goto _end_;
		}
		
		// enable this if you have generated your certificates with password.
		// if certs are generated with '-nodes' option, this is not required
		//SSL_CTX_set_default_passwd_cb(CTX, dtls_password_cb);
		
		if(!SSL_CTX_use_PrivateKey_file(Client->SSL_Ctx, Client->PrivateKeyFile, SSL_FILETYPE_PEM))
		{
			LOG_DEBUG("error: loading private key from file '%s'\n", Client->PrivateKeyFile);
			goto _end_;
		}
	}
	
	if(CACertFile)
	{
		if(!SSL_CTX_load_verify_locations(Client->SSL_Ctx, CACertFile, 0))
		{
			LOG_DEBUG("error: loading CA file '%s'\n", Client->CACertFile);
			goto _end_;
		}
		
		SSL_CTX_set_verify_depth(Client->SSL_Ctx, 2);
	}
	
	SSL_CTX_set_options(Client->SSL_Ctx, SSL_OP_ALL | SSL_OP_NO_SSLv2);
	SSL_CTX_set_verify(Client->SSL_Ctx, SSL_VERIFY_PEER, _VerifyCallback);
	SSL_CTX_set_info_callback(Client->SSL_Ctx, &_InfoCallback);
	//SSL_CTX_set_info_callback(Client->SSL_Ctx, &_InfoCallbackAlt);
	SSL_CTX_set_msg_callback(Client->SSL_Ctx, &_MsgCallback);
	//SSL_CTX_set_timeout(Client->SSL_Ctx, 1);
	
	if(Client->Ciphers)
	{
		if(!SSL_CTX_set_cipher_list(Client->SSL_Ctx, Client->Ciphers))
		{
			LOG_DEBUG("error: SSL_CTX_set_cipher_list()\n");
			ERR_print_errors_fp(stderr);
			goto _end_;
		}
	}
	
	Success = 1;
_end_:
	if(!Success)
	{
		SSL_Client_Close(Client);
		return NULL;
	}
	
	return Client;
}


int SSL_Client_SetFD(TSSLClient *Client, int FD)
{
	if(!Client || FD < 0)
	{
		LOG_DEBUG("error: invalid arguments\n");
		return 0;
	}
	
	if(Client->FD >= 0)
	{
		LOG_DEBUG("error: invalid fd\n");
		return 0;
	}
	Client->FD = FD;
	
	// start a new SSL session
	Client->SSL_Session = SSL_new(Client->SSL_Ctx);
	if(!Client->SSL_Session)
	{
		ERR_print_errors_fp(stderr);
		return 0;
	}
	
	if(!SSL_set_fd(Client->SSL_Session, FD))
	{
		ERR_print_errors_fp(stderr);
		return 0;
	}
	
	if(!SSL_set_cipher_list(Client->SSL_Session, "ALL NULL"))
	{
		LOG_DEBUG("error: SSL_set_cipher_list()\n");
		ERR_print_errors_fp(stderr);
		return 0;
	}
	
	LOG_DEBUG("ssl: beginning SSL connection\n");
	SSL_set_connect_state(Client->SSL_Session);
	
	if(!Net_SetOptionBlock(FD, 0))
	{
		LOG_DEBUG("error: Net_SetOptionBlock()\n");
		return 0;
	}
	
	return 1;
}

int SSL_Client_Connect(TSSLClient *Client)
{
	int Result;
	
	
	if(!Client)
	{
		LOG_DEBUG("error: invalid arguments\n");
		return 0;
	}
	
	Result = SSL_connect(Client->SSL_Session);
	if(Result != 1)
	{
		int Error = SSL_get_error(Client->SSL_Session, Result);
		
		if(Error == SSL_ERROR_WANT_READ)
			return 0;
		
		LOG_DEBUG("error: SSL_connect(): %d: %s\n", Error, _ErrorString(Error));
		ERR_print_errors_fp(stderr);
		return -1;
	}
	LOG_DEBUG("ssl: handshake done\n");
	
	if(Client->SSL_Session->state != SSL_ST_OK)
	{
		ERR_print_errors_fp(stderr);
		return -1;
	}
	
	if(!Net_SetOptionBlock(Client->FD, 1))
	{
		LOG_DEBUG("error: Net_SetOptionBlock()\n");
		return -1;
	}
	
	return 1;
}


void SSL_Server_Close(TSSLServer *Server)
{
	if(Server)
	{
		if(Server->CACertFile)
			free(Server->CACertFile);
		
		if(Server->CertFile)
			free(Server->CertFile);
		
		if(Server->PrivateKeyFile)
			free(Server->PrivateKeyFile);
		
		if(Server->DHFile)
			free(Server->DHFile);
		
		if(Server->Ciphers)
			free(Server->Ciphers);
		
		if(Server->SSL_Session)
		{
			SSL_set_shutdown(Server->SSL_Session, SSL_SENT_SHUTDOWN|SSL_RECEIVED_SHUTDOWN);
			SSL_free(Server->SSL_Session);
		}
		
		if(Server->SSL_Ctx)
			SSL_CTX_free(Server->SSL_Ctx);
		
		free(Server);
	}
}


void SSL_Server_CloseSession(TSSLServer *Server)
{
	if(Server)
	{
		if(Server->SSL_Session)
		{
			SSL_set_shutdown(Server->SSL_Session, SSL_SENT_SHUTDOWN|SSL_RECEIVED_SHUTDOWN);
			SSL_free(Server->SSL_Session);
			Server->SSL_Session = NULL;
		}
		Server->FD = -1;
	}
}


TSSLServer *SSL_Server_Open(char *CertFile, char *PrivateKeyFile, char *CACertFile, char *DHFile, char *Ciphers)
{
	TSSLServer *Server = NULL;
	int Success = 0;
	
	
	// we must provide at least ADH* cipher or standard certificate files
	if(!Ciphers && (!CertFile || !PrivateKeyFile || !CACertFile))
	{
		LOG_DEBUG("error: invalid arguments\n");
		return NULL;
	}
	
	Server = malloc(sizeof(TSSLServer));
	memset(Server, 0, sizeof(TSSLServer));
	
	Server->FD = -1;
	Server->CACertFile = String_Duplicate(CACertFile, 0);
	Server->CertFile = String_Duplicate(CertFile, 0);
	Server->PrivateKeyFile = String_Duplicate(PrivateKeyFile, 0);
	Server->DHFile = String_Duplicate(DHFile, 0);
	Server->Ciphers = String_Duplicate(Ciphers, 0);
	
	Server->SSL_Ctx = SSL_CTX_new(SSLv23_server_method());
	if(!Server->SSL_Ctx)
	{
		ERR_print_errors_fp(stderr);
		goto _end_;
	}
	
	SSL_CTX_set_session_cache_mode(Server->SSL_Ctx, SSL_SESS_CACHE_NO_AUTO_CLEAR | SSL_SESS_CACHE_SERVER);
	
	if(CertFile)
	{
		if(!SSL_CTX_use_certificate_file(Server->SSL_Ctx, CertFile, SSL_FILETYPE_PEM))
		{
			LOG_DEBUG("error: loading server certificate '%s'\n", CertFile);
			ERR_print_errors_fp(stderr);
			goto _end_;
		}
	}
	
	if(PrivateKeyFile)
	{
		if(!SSL_CTX_use_PrivateKey_file(Server->SSL_Ctx, PrivateKeyFile, SSL_FILETYPE_PEM))
		{
			LOG_DEBUG("error: loading server key '%s'\n", PrivateKeyFile);
			ERR_print_errors_fp(stderr);
			goto _end_;
		}
		if(!SSL_CTX_check_private_key(Server->SSL_Ctx))
		{
			ERR_print_errors_fp(stderr);
			goto _end_;
		}
	}
	
	// used to check client certificate, if one
	if(CACertFile)
	{
		if(!SSL_CTX_load_verify_locations(Server->SSL_Ctx, CACertFile, 0))
		{
			LOG_DEBUG("error: loading CA certificate '%s'\n", CACertFile);
			goto _end_;
		}
		
		SSL_CTX_set_verify_depth(Server->SSL_Ctx, 2);
	}
	
	{
		DH *DHData = NULL;
		
		if(DHFile)
			DHData = _LoadDHParam(DHFile);
		else if(CertFile)
			DHData = _LoadDHParam(CertFile);
		
		if(!DHData)
		{
			LOG_DEBUG("warning: using no DH parameters\n");
		}
		else
		{
			SSL_CTX_set_tmp_dh(Server->SSL_Ctx, DHData);
			DH_free(DHData);
		}
	}
	
	SSL_CTX_set_options(Server->SSL_Ctx, SSL_OP_ALL | SSL_OP_NO_SSLv2);
	SSL_CTX_set_verify(Server->SSL_Ctx, SSL_VERIFY_PEER, _VerifyCallback);
	SSL_CTX_set_info_callback(Server->SSL_Ctx, &_InfoCallback);
	//SSL_CTX_set_info_callback(Server->SSL_Ctx, &_InfoCallbackAlt);
	SSL_CTX_set_msg_callback(Server->SSL_Ctx, &_MsgCallback);
	//SSL_CTX_set_timeout(Server->SSL_Ctx, 1);
	
	if(Server->Ciphers)
	{
		if(!SSL_CTX_set_cipher_list(Server->SSL_Ctx, Server->Ciphers))
		{
			LOG_DEBUG("error: SSL_CTX_set_cipher_list()\n");
			ERR_print_errors_fp(stderr);
			goto _end_;
		}
	}
	
	Success = 1;
_end_:
	if(!Success)
	{
		SSL_Server_Close(Server);
		return NULL;
	}
	
	return Server;
}


int SSL_Server_SetFD(TSSLServer *Server, int FD)
{
	if(!Server || FD < 0)
	{
		LOG_DEBUG("error: invalid arguments (Server=%08x,FD=%d)\n", Server, FD);
		return 0;
	}
	
	if(Server->FD >= 0)
	{
		LOG_DEBUG("error: invalid fd\n");
		return 0;
	}
	Server->FD = FD;
	
	Server->SSL_Session = SSL_new(Server->SSL_Ctx);
	if(!Server->SSL_Session)
	{
		LOG_DEBUG("error: SSL_new()\n");
		ERR_print_errors_fp(stdout);
		return 0;
	}
	
	if(!SSL_set_fd(Server->SSL_Session, FD))
	{
		LOG_DEBUG("error: SSL_set_fd()\n");
		ERR_print_errors_fp(stdout);
		return 0;
	}
	
	LOG_DEBUG("ssl: ready to accept a new SSL session\n");
	SSL_set_accept_state(Server->SSL_Session);
	
	if(!Net_SetOptionBlock(FD, 0))
	{
		LOG_DEBUG("error: Net_SetOptionBlock()\n");
		return 0;
	}
	
	return 1;
}


int SSL_Server_Accept(TSSLServer *Server)
{
	int Result;
	
	
	Result = SSL_accept(Server->SSL_Session);
	if(Result != 1)
	{
		int Error = SSL_get_error(Server->SSL_Session, Result);
		
		if(Error == SSL_ERROR_WANT_READ)
			return 0;
		
		LOG_DEBUG("error: SSL_accept(): %d: %s\n", Error, _ErrorString(Error));
		ERR_print_errors_fp(stderr);
		return -1;
	}
	LOG_DEBUG("ssl: handshake done\n");
	
	if(!Net_SetOptionBlock(Server->FD, 1))
	{
		LOG_DEBUG("error: Net_SetOptionBlock()\n");
		return -1;
	}
	
	return 1;
}
