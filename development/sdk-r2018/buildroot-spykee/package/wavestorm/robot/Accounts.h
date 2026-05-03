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

#ifndef _INC_ACCOUNTS_
#define _INC_ACCOUNTS_

#define ADMIN_ACCOUNT	"admin"

typedef struct
{
	char *Login;
	char *Password;
}TAccount;


void		Accounts_Destroy(void);
int			Accounts_Reload(char *String);
TAccount *	Accounts_FindByLogin(char *Login);
TAccount *	Accounts_GetAtIndex(int ID);


#endif
