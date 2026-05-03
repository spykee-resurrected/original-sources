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
#include <ctype.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef WIN32
#include <io.h>
#include <windows.h>
#endif
#include <time.h>

#include <FileSystem.h>
#include <Log.h>
#include <TimeTools.h>


int FileSystem_FileToBuffer(char *Filename, BYTE *Buffer, int *pszBuffer)
{
	FILE *File;
	int FileSize, szRead;
	
	
	if(!Filename || !Buffer || !pszBuffer)
	{
		LOG_DEBUG("error: invalid arguments\n");
		return 0;
	}
	
	File = fopen(Filename, "rb");
	if(!File)
	{
		LOG_DEBUG("error: opening file '%s'\n", Filename);
		return 0;
	}
	
	fseek(File, 0, SEEK_END);
	FileSize = ftell(File);
	fseek(File, 0, SEEK_SET);
	
	if(FileSize > *pszBuffer)
	{
		LOG_DEBUG("error: buffer too small (%d/%d bytes)\n", *pszBuffer, FileSize);
		fclose(File);
		return 0;
	}
	szRead = fread(Buffer, 1, FileSize, File);
	fclose(File);
	
	if(szRead != FileSize)
	{
		LOG_DEBUG("error: truncated read (%d/%d bytes)\n", szRead, FileSize);
		return 0;
	}
	
	*pszBuffer = FileSize;
	
	return 1;
}


int FileSystem_BufferToFile(BYTE *Buffer, int szBuffer, char *Filename)
{
	FILE *File;
	int szWrite;
	
	
	if(!Filename || (szBuffer && !Buffer))
	{
		LOG_DEBUG("error: invalid arguments\n");
		return 0;
	}
	
	File = fopen(Filename, "wb");
	if(!File)
	{
		LOG_DEBUG("error: opening file '%s'\n", Filename);
		return 0;
	}
	
	szWrite = 0;
	if(szBuffer)
		szWrite = fwrite(Buffer, 1, szBuffer, File);
	
	fclose(File);
	
	if(szWrite != szBuffer)
	{
		LOG_DEBUG("error: truncated read (%d/%d bytes)\n", szWrite, szBuffer);
		return 0;
	}
	
	return 1;
}


int FileSystem_FileExists(char *Path)
{
	struct stat Status;
	
	if(stat(Path, &Status) < 0)
		return 0;
	
	//if(_S_ISDIR(Status.st_mode))
#ifdef WIN32
	if(_S_ISREG(Status.st_mode))
#else
	if(S_ISREG(Status.st_mode))
#endif
		return 1;
	
	return 0;
}


int FileSystem_FolderExists(char *Path)
{
	struct stat Status;
	
	if(stat(Path, &Status) < 0)
		return 0;
	
#ifdef WIN32
	if(_S_ISDIR(Status.st_mode))
#else
	if(S_ISDIR(Status.st_mode))
#endif
		return 1;
	
	return 0;
}


int FileSystem_FileSize(char *Filename)
{
	struct stat Status;
	
	if(stat(Filename, &Status) < 0)
		return -1;
	
#ifdef WIN32
	if(_S_ISREG(Status.st_mode))
#else
	if(S_ISREG(Status.st_mode))
#endif
		return Status.st_size;
	
	return -1;
}


int FileSystem_FileDelete(char *Filename)
{
	return !unlink(Filename);
}


#ifdef WIN32
#define DEFAULT_SLASH					'/'
#define DEFAULT_DIR_SEPARATOR			';'
#define IS_SLASH(c)						((c) == '/' || (c) == '\\')
#define IS_ABSOLUTE_PATH(path, len)		(len >= 2 && ((isalpha(path[0]) && path[1] == ':')))
#endif

#ifdef LINUX
#define DEFAULT_SLASH					'/'
#define DEFAULT_DIR_SEPARATOR			':'
#define IS_SLASH(c)						((c) == '/')
#define IS_ABSOLUTE_PATH(path, len)		(IS_SLASH(path[0]))
#endif

static int _Path_Cleanup(char *AbsPath)
{
	char *pBufWrite, *pBuf;
	int SlashFound = 0;
	
	
	pBuf = &AbsPath[0];
	pBufWrite = pBuf;
	while(*pBuf)
	{
		if(IS_SLASH(*pBuf))
		{
			if(SlashFound)
			{
				pBuf++;
				continue;
			}
			SlashFound = 1;
			*pBufWrite++ = DEFAULT_SLASH;
		}
		else
		{
			SlashFound = 0;
			
			if(pBufWrite != pBuf)
				*pBufWrite = *pBuf;
			pBufWrite++;
		}
		
		pBuf++;
	}
	*pBufWrite = 0;
	
	return (int)(pBufWrite - &AbsPath[0]);
}


int FileSystem_RealPath(char *Path, char *ResolvedPath, int *pszResolvedPath)
{
	char AbsPath[512], *Tokens[512], *pBuf;
	int i, lPath, lAbsPath, lTokens, lResolvedPath, szResolvedPath;
	
	
	if(!Path || !ResolvedPath || !pszResolvedPath)
	{
		LOG_DEBUG("error: invalid arguments\n");
		return 0;
	}
	
	szResolvedPath = *pszResolvedPath;
	lPath = strlen(Path);
	
	if(IS_ABSOLUTE_PATH(Path, lPath))
	{
		// copy string
		
		if(lPath >= szResolvedPath - 1)
			return 0;
		
		memcpy(AbsPath, Path, lPath);
		AbsPath[lPath] = 0;
	}
	else
	{
		//	copy cwd then concatenate string
		if(!getcwd(AbsPath, sizeof(AbsPath)))
			return 0;
		
		lAbsPath = strlen(AbsPath);
		if(lAbsPath + lPath + 1 >= sizeof(AbsPath))
			return 0;
		
		AbsPath[lAbsPath] = DEFAULT_SLASH;
		memcpy(&AbsPath[lAbsPath + 1], Path, lPath + 1);
		lAbsPath += 1 + lPath;
	}
	
	// override default slash, and drop duplicate
	lAbsPath = _Path_Cleanup(AbsPath);
	
	if(lAbsPath >= szResolvedPath - 1)
		return 0;
	
	//printf("[%s]\n", AbsPath);
	
	// build tree
	{
		lTokens = 0;
		pBuf = &AbsPath[0];
		memset(Tokens, 0, sizeof(Tokens));
		for(i=0;i<lAbsPath;i++)
		{
			if(IS_SLASH(AbsPath[i]))
			{
				Tokens[lTokens++] = pBuf;
				AbsPath[i] = 0;
				pBuf = &AbsPath[i + 1];
			}
		}
		Tokens[lTokens++] = pBuf;
	}
	
	/*
	for(i=0;i<lTokens;i++)
	{
		printf("[%s]", Tokens[i]);
	}
	printf("\n");
	*/
	
	// simplify tree
	// skip first token (root), should check for error
	for(i=1;i<lTokens;i++)
	{
		/*
		int k;
		printf("(%d/%d) ", i, lTokens);
		for(k=0;k<lTokens;k++)
		{
			if(k != i)
				printf("[%s]", Tokens[k]);
			else
				printf(">%s<", Tokens[k]);
		}
		printf("\n");
		*/
		
		// throw "."
		if(strcmp(Tokens[i], ".") == 0)
		{
			// shift down
			memmove(&Tokens[i], &Tokens[i + 1], (lTokens - i - 1) * sizeof(char*));
			lTokens--;
			i--;
			continue;
		}
		
		if(strcmp(Tokens[i], "..") == 0)
		{
			if(i <= 1)
			{
				// .. conducts to /, just shift all > 1 to 0 offset
				// shift down
				memmove(&Tokens[i], &Tokens[i + 1], (lTokens - i - 1) * sizeof(char*));
				lTokens--;
				i--;
				continue;
			}
			else
			{
				// shift all > i to i-1 offset
				//printf("move %d tokens from %d to %d\n", lTokens - i - 1, i + 1, i - 1);
				memmove(&Tokens[i - 1], &Tokens[i + 1], (lTokens - i - 1) * sizeof(char*));
				lTokens -= 2;
				i -= 2;
				continue;
			}
		}
	}
	
	/*
	for(i=0;i<lTokens;i++)
	{
		printf("[%s]", Tokens[i]);
	}
	printf("\n");
	*/
	
	// rebuild string
	{
		int lToken;
		
		
		pBuf = &ResolvedPath[0];
		for(i=0;i<lTokens;i++)
		{
			lToken = strlen(Tokens[i]);
			
			memcpy(pBuf, Tokens[i], lToken);
			pBuf += lToken;
			*pBuf++ = DEFAULT_SLASH;
		}
		// remove trailing '/', only if Tokens[0] is not empty (linux) and lTokens > 0 (at least 1 folder)
		if(lTokens && Tokens[0][0])
			pBuf[-1] = 0;
		else
			*pBuf = 0;
	}
	
	//printf("[%s]\n", ResolvedPath);
	// cleanup again
	lResolvedPath = _Path_Cleanup(ResolvedPath);
	*pszResolvedPath = lResolvedPath;
	
	return 1;
}


int FileSystem_GetTempPath(char *Path, int szPath)
{
	char TmpPath[256];
	int lTmpPath;
	
	
	if(!Path || szPath <= 0)
		return 0;
	
	memset(TmpPath, 0, sizeof(TmpPath));
	
#ifdef WIN32
	lTmpPath = GetTempPath(sizeof(TmpPath), TmpPath);
	if(TmpPath[lTmpPath - 1] == '\\' || TmpPath[lTmpPath - 1] == '/')
	{
		TmpPath[lTmpPath - 1] = 0;
		lTmpPath--;
	}
#else
	lTmpPath = snprintf(TmpPath, sizeof(TmpPath) - 1, "/tmp");
#endif
	
	if(lTmpPath >= szPath)
		return 0;
	
	memcpy(Path, TmpPath, lTmpPath + 1);
	
	return lTmpPath;
}


int FileSystem_GetTempFilename(char *Filename, int szFilename, char *Prefix)
{
	char TmpFilename[512];
	int lTmpFilename, lPrefix, PID, lSuffix;
	DWORD Tick, RandArray[2];
	
	
	if(!Filename || szFilename <= 0)
		return 0;
	
	//memset(TmpFilename, 0, sizeof(TmpFilename));
	lPrefix = 0;
	if(Prefix)
		lPrefix = strlen(Prefix);
	
	lTmpFilename = FileSystem_GetTempPath(TmpFilename, sizeof(TmpFilename));
	if(lTmpFilename <= 0)
		return 0;
	
	PID = getpid();
	//Tick = Time_GetTick();
	Tick = time(NULL);
#ifdef WIN32
	RandArray[0] = GetCurrentThreadId();
	RandArray[1] = (DWORD)GetDesktopWindow();
#else
	{
		int szRandArray = sizeof(RandArray);
		FileSystem_FileToBuffer("/dev/urandom", (BYTE*)RandArray, &szRandArray);
	}
#endif
	
	if(lPrefix)
		lSuffix = snprintf(TmpFilename + lTmpFilename, sizeof(TmpFilename) - lTmpFilename - 1, "%c%s.%08x.%08x.tmp", DEFAULT_SLASH, Prefix, RandArray[0], RandArray[1]);
	else
		lSuffix = snprintf(TmpFilename + lTmpFilename, sizeof(TmpFilename) - lTmpFilename - 1, "%c%08x.%08x.tmp", DEFAULT_SLASH, RandArray[0], RandArray[1]);
	
	if(FileSystem_FileExists(TmpFilename))
	{
		int i;
		
		for(i=0;i<128;i++)
		{
			if(lPrefix)
				lSuffix = snprintf(TmpFilename + lTmpFilename, sizeof(TmpFilename) - lTmpFilename - 1, "%c%s.%08x.%08x.%08x.tmp", DEFAULT_SLASH, Prefix, RandArray[0], RandArray[1], i);
			else
				lSuffix = snprintf(TmpFilename + lTmpFilename, sizeof(TmpFilename) - lTmpFilename - 1, "%c%08x.%08x.%08x.tmp", DEFAULT_SLASH, RandArray[0], RandArray[1], i);
			
			if(!FileSystem_FileExists(TmpFilename))
				goto _ok_;
		}
		
		return 0;
	}
	
_ok_:
	lTmpFilename += lSuffix;
	if(lTmpFilename >= szFilename)
		return 0;
	
	memcpy(Filename, TmpFilename, lTmpFilename + 1);
	
	return lTmpFilename;
}
