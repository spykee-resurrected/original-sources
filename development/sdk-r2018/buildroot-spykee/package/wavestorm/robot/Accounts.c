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

#include <Accounts.h>
#include <Strings.h>
#include <Log.h>


static TAccount *Accounts = NULL;
static int lAccounts = 0;


void Accounts_Destroy(void)
{
	LOG_DEBUG("accounts: destroy\n");
	if(Accounts)
	{
		int i;
		
		for(i=0;i<lAccounts;i++)
		{
			if(Accounts[i].Login)
				free(Accounts[i].Login);
			if(Accounts[i].Password)
				free(Accounts[i].Password);
		}
		free(Accounts);
	}
	
	Accounts = NULL;
	lAccounts = 0;
}


int Accounts_Reload(char *String)
{
	char **AccountList, *pAccount, *pSep, *Login, *Password;
	int i, lAccountList, lLogin;
	
	
	LOG_DEBUG("accounts: reload\n");
	Accounts_Destroy();
	
	LOG_DEBUG("accounts: [%s]\n", String);
	
	AccountList = String_Split(String, ';', &lAccountList);
	if(!AccountList)
		return 0;
	
	for(i=0;i<lAccountList;i++)
	{
		pAccount = AccountList[i];
		pSep = strstr(pAccount, ":");
		if(!pSep)
			continue;
		
		lLogin = (int)(pSep - pAccount);
		Login = malloc(lLogin + 1);
		memcpy(Login, pAccount, lLogin);
		Login[lLogin] = 0;
		
		Password = strdup(pSep + 1);
		
		LOG_DEBUG("accounts: adding [%s]/[%s] [%d][%d]\n", Login, Password, lLogin, strlen(Password));
		
		Accounts = realloc(Accounts, (lAccounts + 1) * sizeof(TAccount));
		Accounts[lAccounts].Login = Login;
		Accounts[lAccounts].Password = Password;
		lAccounts++;
	}
	
	String_DestroySplitArray(AccountList);
	
	return 1;
}


TAccount * Accounts_FindByLogin(char *Login)
{
	int i;
	
	LOG_DEBUG("accounts: find login %s\n", Login);
	
	for(i=0;i<lAccounts;i++)
	{
		if(strcmp(Accounts[i].Login, Login) == 0)
		{
			LOG_DEBUG("accounts: login %s found at index %d\n", Login, i);
			return &Accounts[i];
		}
	}
	
	LOG_DEBUG("accounts: login %s not found\n", Login);
	
	return NULL;
}


TAccount * Accounts_GetAtIndex(int ID)
{
	if(ID < 0 || ID >= lAccounts)
		return NULL;
	
	return &Accounts[ID];
}
