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

#include <VFC.h>
#include <Log.h>


#define FILE_CHUNK	"VFC "
#define FRAME_CHUNK	"FRAME"


TVFC *VFC_WriteOpen(char *Filename, int Width, int Height, int FrameRate, char *ImgFormat)
{
	TVFC *VFC;
	FILE *File;
	BYTE lImgFormat;
	
	
	if(!Filename || !ImgFormat)
		return NULL;
	
	if(Width <= 0 || Height <= 0)
		return NULL;
	
	File = fopen(Filename, "wb");
	if(!File)
		return NULL;
	
	// header
	// magic
	fwrite(FILE_CHUNK, 1, 4, File);
	
	// add cluster as in id3tag ???
	// [CHUNK][size][value]
	
	// resolution
	fwrite(&Width, 1, 4, File);
	fwrite(&Height, 1, 4, File);
	
	// frame rate
	fwrite(&FrameRate, 1, 4, File);
	
	// format string
	lImgFormat = strlen(ImgFormat);
	fwrite(&lImgFormat, 1, 1, File);
	
	fwrite(ImgFormat, 1, lImgFormat, File);
	
	VFC = malloc(sizeof(TVFC));
	memset(VFC, 0, sizeof(TVFC));
	
	VFC->File = File;
	VFC->Filename = strdup(Filename);
	VFC->Width = Width;
	VFC->Height = Height;
	VFC->FrameRate = FrameRate;
	VFC->ImgFormat = strdup(ImgFormat);
	
	return VFC;
}


int VFC_WriteFrame(TVFC *VFC, BYTE *Frame, int szFrame)
{
	int szWrite, lFrameChunk;
	
	
	if(!VFC || !Frame || szFrame <= 0)
		return 0;
	
	lFrameChunk = strlen(FRAME_CHUNK);
	szWrite = fwrite(FRAME_CHUNK, 1, lFrameChunk, VFC->File);
	if(szWrite != lFrameChunk)
		return 0;
	
	szWrite = fwrite(&szFrame, 1, 4, VFC->File);
	if(szWrite != 4)
		return 0;
	
	szWrite = fwrite(Frame, 1, szFrame, VFC->File);
	if(szWrite != szFrame)
		return 0;
	
	return (szFrame + 4 + lFrameChunk);
}


void VFC_WriteClose(TVFC *VFC)
{
	if(VFC)
	{
		if(VFC->File)
			fclose(VFC->File);
		
		if(VFC->Filename)
			free(VFC->Filename);
		
		if(VFC->ImgFormat)
			free(VFC->ImgFormat);
		
		free(VFC);
	}
}


TVFC *VFC_ReadOpen(char *Filename)
{
	TVFC *VFC = NULL;
	FILE *File;
	char Chunk[4], *ImgFormat = NULL;
	int Width, Height, FrameRate, Success = 0;
	BYTE lImgFormat = 0;
	
	
	if(!Filename)
		return NULL;
	
	File = fopen(Filename, "rb");
	if(!File)
		return NULL;
	
	// magic
	memset(Chunk, 0, sizeof(Chunk));
	fread(Chunk, 1, 4, File);
	if(memcmp(Chunk, FILE_CHUNK, 4) != 0)
	{
		printf("error: invalid file chunk\n");
		goto _end_;
	}
	
	// resolution
	if(fread(&Width, 1, 4, File) != 4)
		goto _end_;
	
	if(fread(&Height, 1, 4, File) != 4)
		goto _end_;
	
	// frame rate
	if(fread(&FrameRate, 1, 4, File) != 4)
		goto _end_;
	
	// format
	if(fread(&lImgFormat, 1, 1, File) != 1)
		goto _end_;
	
	ImgFormat = malloc(lImgFormat + 1);
	memset(ImgFormat, 0, lImgFormat + 1);
	if(fread(ImgFormat, 1, lImgFormat, File) != lImgFormat)
		goto _end_;
	
	VFC = malloc(sizeof(TVFC));
	memset(VFC, 0, sizeof(TVFC));
	
	VFC->File = File;
	VFC->Filename = strdup(Filename);
	VFC->Width = Width;
	VFC->Height = Height;
	VFC->FrameRate = FrameRate;
	VFC->ImgFormat = ImgFormat;
	
	Success = 1;
	
_end_:
	if(!Success)
	{
		if(File)
			fclose(File);
		if(ImgFormat)
			free(ImgFormat);
		
		return NULL;
	}
	
	return VFC;
}


int VFC_ReadRewind(TVFC *VFC)
{
	if(!VFC)
		return 0;
	
	fseek(VFC->File, 17 + strlen(VFC->ImgFormat), SEEK_SET);
	
	return 1;
}


int VFC_ReadFrame(TVFC *VFC, BYTE *Frame, int *pszFrame)
{
	int szRead, lFrameChunk, lFrame;
	char Chunk[32];
	
	
	if(!VFC || !Frame)
	{
		LOG_DEBUG("error: invalid arguments\n");
		return 0;
	}
	
	if(feof(VFC->File))
	{
		LOG_DEBUG("error: eof\n");
		return 0;
	}
	
	lFrameChunk = strlen(FRAME_CHUNK);
	szRead = fread(Chunk, 1, lFrameChunk, VFC->File);
	if(szRead != lFrameChunk)
	{
		LOG_DEBUG("error: reading frame chunck\n");
		return 0;
	}
	
	if(memcmp(Chunk, FRAME_CHUNK, lFrameChunk) != 0)
	{
		LOG_DEBUG("error: invalid frame chunck at offset %d\n", ftell(VFC->File));
		//LOG_DEBUG("error: invalid frame chunck [%.*s]\n", lFrameChunk, Chunk);
		return 0;
	}
	
	szRead = fread(&lFrame, 1, 4, VFC->File);
	if(szRead != 4)
	{
		LOG_DEBUG("error: reading frame size\n");
		return 0;
	}
	
	if(*pszFrame < lFrame)
	{
		LOG_DEBUG("error: buffer too small\n");
		return 0;
	}
	
	szRead = fread(Frame, 1, lFrame, VFC->File);
	if(szRead != lFrame)
	{
		LOG_DEBUG("error: reading frame\n");
		return 0;
	}
	
	*pszFrame = lFrame;
	
	return 1;
}


void VFC_ReadClose(TVFC *VFC)
{
	if(VFC)
	{
		if(VFC->File)
			fclose(VFC->File);
		
		if(VFC->Filename)
			free(VFC->Filename);
		
		if(VFC->ImgFormat)
			free(VFC->ImgFormat);
		
		free(VFC);
	}
}
