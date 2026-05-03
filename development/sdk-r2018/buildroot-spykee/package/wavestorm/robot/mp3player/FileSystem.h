#ifndef _INC_FILE_SYSTEM_H_
#define _INC_FILE_SYSTEM_H_

#include <Types.h>

int FileSystem_FileToBuffer(char *Filename, uint8 *Buffer, int *pszBuffer);
int FileSystem_BufferToFile(uint8 *Buffer, int szBuffer, char *Filename);

int FileSystem_FileExists(char *Path);
int FileSystem_FolderExists(char *Path);

int FileSystem_RealPath(char *Path, char *ResolvedPath, int *pszResolvedPath);

int FileSystem_FileSize(char *Filename);

int FileSystem_FileDelete(char *Filename);

// returns the lenght of the temporary path written in Path, 0 otherwise
int FileSystem_GetTempPath(char *Path, int szPath);
int FileSystem_GetTempFilename(char *Filename, int szFilename, char *Prefix);

#endif
