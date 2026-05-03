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

#ifndef _INC_CONNECTION_
#define _INC_CONNECTION_

int		Connection_Init(char *LogFile);
void	Connection_Cleanup(void);

int		Connection_Open(void);
void	Connection_Close(void);
void	Connection_CloseSession(void);

void	Connection_SetAuthenticateCb(int (*pOnAuthenticate)(char *Login, char *Password));
void	Connection_SetLoginCb(void (*pOnLogin)(char *Login));
void	Connection_SetLogoutCb(void (*pOnLogout)(void));
void	Connection_SetNatTravServer(char *NatTravServer);

void	Connection_HeartBeat(int AllowDirectRemote, int *HavePendingData);

int		Connection_HaveAdminPrivilege(void);

int		Connection_Read(uint8 *pType, uint8 *Buffer, int *pszBuffer);
int		Connection_Write(uint8 Type, uint8 *Buffer, int szBuffer);


int		Connection_IsLocal(void);

#endif
