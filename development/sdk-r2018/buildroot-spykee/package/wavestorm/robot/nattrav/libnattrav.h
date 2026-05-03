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

#ifndef _INC_LIB_NATTRAV_H_
#define _INC_LIB_NATTRAV_H_

#define NATTRAV_ERRORID_NONE					0
#define NATTRAV_ERRORID_INVALID_CREDENTIALS		1
#define NATTRAV_ERRORID_RECIPIENT_NOT_FOUND		2
#define NATTRAV_ERRORID_RECIPIENT_NOT_AVAILABLE	3
#define NATTRAV_ERRORID_CONNECTION_WITH_CB		4
#define NATTRAV_ERRORID_FAILED					5
#define NATTRAV_ERRORID_INTERNAL				0xffffffff


#ifndef _LIB_NATTRAV_SOURCE_
#ifdef WIN32
#define DLL_IMPORT	__declspec(dllimport)
#else
#define DLL_IMPORT
#endif


DLL_IMPORT int		Nattrav_Init(char *LogFile);
DLL_IMPORT void *	Nattrav_Open(void);
DLL_IMPORT int		Nattrav_SetParameter(void *Handle, char *Name, char *Value);
DLL_IMPORT int		Nattrav_Connect(void *Handle, int *pErrorID, int *pSocket);
DLL_IMPORT int		Nattrav_Close(void *Handle);
DLL_IMPORT void		Nattrav_Cleanup(void);
DLL_IMPORT char *	Nattrav_ErrorString(int ErrorID);
#endif

#endif
