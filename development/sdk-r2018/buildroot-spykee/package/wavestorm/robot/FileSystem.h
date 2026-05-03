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

#ifndef _INC_FILE_SYSTEM_H_
#define _INC_FILE_SYSTEM_H_

#include <Types.h>

int FileSystem_FileToBuffer(char *Filename, BYTE *Buffer, int *pszBuffer);
int FileSystem_BufferToFile(BYTE *Buffer, int szBuffer, char *Filename);

int FileSystem_FileExists(char *Path);
int FileSystem_FolderExists(char *Path);

int FileSystem_RealPath(char *Path, char *ResolvedPath, int *pszResolvedPath);

int FileSystem_FileSize(char *Filename);

int FileSystem_FileDelete(char *Filename);

// returns the lenght of the temporary path written in Path, 0 otherwise
int FileSystem_GetTempPath(char *Path, int szPath);
int FileSystem_GetTempFilename(char *Filename, int szFilename, char *Prefix);

#endif
