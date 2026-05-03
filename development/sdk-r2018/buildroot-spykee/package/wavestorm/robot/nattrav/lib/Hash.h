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

#ifndef _INC_HASH_H_
#define _INC_HASH_H_

#include <Types.h>

/* 32 bits hash */
uint32	Hash_DJBX33A(uint8 *Key, int lKey);
uint32	Hash_BJDDJ(uint8 *Key, int lKey);
uint32	Hash_CRC32(uint8 *Key, int lKey);
uint32	Hash_SQLITE(uint8 *Key, int lKey);

/* 160 bits */
#define SHA1_DIGEST_SIZE	20
#define SHA1_STRING_DIGEST_SIZE	((SHA1_DIGEST_SIZE * 2) + 1)

/* SHA1 context. */
typedef struct
{
	uint32	State[5];		// state (ABCD)
	uint32	Count[2];		// number of bits, modulo 2^64 (lsb first)
	uint8	Buffer[64];		// input buffer
	
}THashSHA1;

void Hash_SHA1_Init(THashSHA1 *Ctx);
void Hash_SHA1_Update(THashSHA1 *Ctx, const uint8 *Buffer, int lBuffer);
void Hash_SHA1_Final(uint8 Hash[SHA1_DIGEST_SIZE], THashSHA1 *Ctx);
void Hash_SHA1_Digest(char *String, uint8 *Digest);


typedef uint32 (*Hash_Callback)(uint8 *Key, int lKey);

/* hash table */
typedef struct
{
	void **	Data;
	int		nData;
	
}THashTableRow;

typedef struct
{
	int				Modulo;
	int				StringOffset;
	int				lStringOffset;
	int				nItems;
	Hash_Callback	Callback;
	
	// cursor to walk through data
	int				iCursor;
	int				jCursor;
	
	THashTableRow *	Hash;	/* number of elements = Modulo */
	
}THashTable;

typedef void (*HashTable_DestroyDataCallback)(void *Data);

#define STACK_OFFSET_OF(structure,element)	((int)&((structure*)0)->element)

THashTable *	HashTable_Create(int Modulo, int StringOffset, int lStringOffset, Hash_Callback Callback);
void			HashTable_Destroy(THashTable *HashTable, HashTable_DestroyDataCallback DestroyCallback);

#define			HashTable_Count(u)	((u)->nItems)
int				HashTable_Add(THashTable *HashTable, void *Data);
int				HashTable_Delete(THashTable *HashTable, char *String, int lString, HashTable_DestroyDataCallback DestroyCallback);
void *			HashTable_Search(THashTable *HashTable, char *String, int lString);

void *			HashTable_First(THashTable *HashTable);
void *			HashTable_Next(THashTable *HashTable);

void			HashTable_Dump(THashTable *HashTable);
void			HashTable_Statistics(THashTable *HashTable);

#endif
