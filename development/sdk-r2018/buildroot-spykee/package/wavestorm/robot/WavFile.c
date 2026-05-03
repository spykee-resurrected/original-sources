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

#include <WavFile.h>
#include <Log.h>


static int _WavFile_WriteHeader(TWavFile *WavFile)
{
	int i;
	short s;
	
	
	WavFile->DataOffset = 0;
	WavFile->nDataSamples = 0;
	WavFile->DataSize = 0;
	WavFile->FileSize = 0;
	
	switch(WavFile->FormatTag)
	{
		case WAVE_FORMAT_PCM:
		{
			fwrite("RIFF", sizeof(char), 4, WavFile->Stream);
			
			i=0;
			fwrite(&i, sizeof(int), 1, WavFile->Stream);
			
			fwrite("WAVE", sizeof(char), 4, WavFile->Stream);
			
			fwrite("fmt ", sizeof(char), 4, WavFile->Stream);
			
			i=16;
			fwrite(&i, sizeof(int), 1, WavFile->Stream);
			
			s=1;
			fwrite(&s, sizeof(short), 1, WavFile->Stream);
			
			s = (short)WavFile->nChannels;
			fwrite(&WavFile->nChannels, sizeof(short), 1, WavFile->Stream);
			fwrite(&WavFile->SampleRate, sizeof(int), 1, WavFile->Stream);
			fwrite(&WavFile->BitsPerSec, sizeof(int), 1, WavFile->Stream);
			
			s = (short)WavFile->BytesPerSample;
			fwrite(&WavFile->BytesPerSample, sizeof(short), 1, WavFile->Stream);
			
			s = (short)WavFile->BitsPerSample;
			fwrite(&s, sizeof(short), 1, WavFile->Stream);
			
			fwrite("data", sizeof(char), 4, WavFile->Stream);
			
			// Length of data to follow, completed in wav_close
			i=0;
			fwrite(&i, sizeof(int), 1, WavFile->Stream);
			
			WavFile->DataOffset = 44;
			
			return 1;
		}
		default:
			return 0;
	}
	return 0;
}


TWavFile * WavFile_WriteOpen(char * Filename, int FormatTag, int nChannels, int SampleRate, int BitsPerSample)
{
	TWavFile * WavFile;
	FILE *File;
	
	
	if(FormatTag != WAVE_FORMAT_PCM)
	{
		LOG_DEBUG("error: invalid format tag\n");
		return NULL;
	}
	
	if(SampleRate != 8000
	&& SampleRate != 11025
	&& SampleRate != 16000
	&& SampleRate != 22050
	&& SampleRate != 24000
	&& SampleRate != 32000
	&& SampleRate != 44100
	&& SampleRate != 48000)
	{
		LOG_DEBUG("error: invalid sample rate\n");
		return NULL;
	}
	
	if(nChannels != 1 && nChannels != 2)
	{
		LOG_DEBUG("error: invalid number of channel\n");
		return NULL;
	}
	
	if(BitsPerSample != 16 && BitsPerSample != 8)
	{
		LOG_DEBUG("error: invalid bits per sample\n");
		return NULL;
	}
	
	File = fopen(Filename, "wb");
	if(!File)
	{
		LOG_DEBUG("error: opening file '%s'\n", Filename);
		return NULL;
	}
	
	WavFile = (TWavFile*)malloc(sizeof(TWavFile));
	memset(WavFile, 0, sizeof(TWavFile));
	
	WavFile->Stream = File;
	//WavFile->Mode = WAV_WRITE;
	WavFile->FormatTag = FormatTag;
	WavFile->nChannels = nChannels;
	WavFile->SampleRate = SampleRate;
	WavFile->BitsPerSample = BitsPerSample;
	WavFile->BytesPerSample = nChannels * BitsPerSample / 8;
	WavFile->BitsPerSec = SampleRate * WavFile->BytesPerSample;
	
	_WavFile_WriteHeader(WavFile);
	
	return WavFile;
}


int WavFile_Write(TWavFile *WavFile, BYTE *Buffer, int szBuffer)
{
	int n;
	
	if(!WavFile)
		return 0;
	
	n = fwrite(Buffer, 1, szBuffer, WavFile->Stream);
	if(n > 0)
		WavFile->DataSize += n;
	
	return n;
}


void WavFile_WriteClose(TWavFile *WavFile)
{
	int RiffSize;
	
	if(!WavFile)
		return;
	
	fseek(WavFile->Stream, WavFile->DataOffset - 4, SEEK_SET);
	fwrite(&WavFile->DataSize, 1, 4, WavFile->Stream);
	
	fseek(WavFile->Stream, 4, SEEK_SET);
	RiffSize = WavFile->DataSize + WavFile->DataOffset - 8;
	fwrite(&RiffSize, 1, 4, WavFile->Stream);
	
	fclose(WavFile->Stream);
	free(WavFile);
}


static int _WavFile_ReadHeader(TWavFile *WavFile)
{
	char Magic[4];
	int i, RiffSize;
	short s;
	
	
	fread(Magic, 1, 4, WavFile->Stream);
	if(memcmp(Magic, "RIFF", 4) != 0)
		return 0;
	
	fread(&RiffSize, 1, 4, WavFile->Stream);
	
	fread(Magic, 1, 4, WavFile->Stream);
	if(memcmp(Magic, "WAVE", 4) != 0)
		return 0;
	
	fread(Magic, 1, 4, WavFile->Stream);
	if(memcmp(Magic, "fmt ", 4) != 0)
		return 0;
	
	// fmt size
	fread(&i, 1, 4, WavFile->Stream);
	if(i != 16)
		return 0;
	
	// format PCM
	fread(&s, 1, 2, WavFile->Stream);
	if(s != WAVE_FORMAT_PCM)
		return 0;
	WavFile->FormatTag = s;
	
	fread(&s, sizeof(short), 1, WavFile->Stream);
	WavFile->nChannels = (int)s;
	
	fread(&WavFile->SampleRate, sizeof(int), 1, WavFile->Stream);
	fread(&WavFile->BitsPerSec, sizeof(int), 1, WavFile->Stream);
	
	fread(&s, sizeof(short), 1, WavFile->Stream);
	WavFile->BytesPerSample = (int)s;
	
	fread(&s, sizeof(short), 1, WavFile->Stream);
	WavFile->BitsPerSample = (int)s;
	
	fread(Magic, 1, 4, WavFile->Stream);
	if(memcmp(Magic, "data", 4) != 0)
		return 0;
	
	WavFile->DataOffset = 44;
	fread(&WavFile->DataSize, 1, 4, WavFile->Stream);
	if(WavFile->DataSize + WavFile->DataOffset - 8 != RiffSize)
	{
		LOG_DEBUG("error: invalid riff size\n");
		return 0;
	}
	
	// fixme: all checks here, recover too short/long files
	if(WavFile->DataSize != WavFile->FileSize - WavFile->DataOffset)
	{
		if(WavFile->DataSize > WavFile->FileSize - WavFile->DataOffset)
		{
			LOG_DEBUG("warning: seems to be a truncated wav file\n");
			WavFile->DataSize = WavFile->FileSize - WavFile->DataOffset;
		}
		else
		{
			// do not update size in this case
			LOG_DEBUG("warning: padding data at end of file\n");
		}
	}
	
	WavFile->nDataSamples = WavFile->DataSize / (WavFile->nChannels * WavFile->BitsPerSample / 8);
	
	return 1;
}


TWavFile * WavFile_ReadOpen(char * Filename)
{
	TWavFile WavFile, *pWavFile;
	FILE *File;
	
	memset(&WavFile, 0, sizeof(TWavFile));
	
	File = fopen(Filename, "rb");
	if(!File)
	{
		LOG_DEBUG("error: opening file '%s'\n", Filename);
		return NULL;
	}
	
	WavFile.Stream = File;
	
	fseek(File, 0, SEEK_END);
	WavFile.FileSize = ftell(File);
	fseek(File, 0, SEEK_SET);
	
	if(WavFile.FileSize < 44)
	{
		LOG_DEBUG("error: file too small (%d bytes), should be at least 44 bytes\n", WavFile.FileSize);
		fclose(File);
		return NULL;
	}
	
	if(!_WavFile_ReadHeader(&WavFile))
	{
		fclose(File);
		return NULL;
	}
	
	pWavFile = malloc(sizeof(TWavFile));
	memcpy(pWavFile, &WavFile, sizeof(TWavFile));
	
	return pWavFile;
}


int WavFile_Read(TWavFile *WavFile, BYTE *Buffer, int szBuffer)
{
	if(!WavFile)
		return 0;
	
	return fread(Buffer, 1, szBuffer, WavFile->Stream);
}


void WavFile_ReadClose(TWavFile *WavFile)
{
	if(WavFile)
	{
		if(WavFile->Stream)
			fclose(WavFile->Stream);
		free(WavFile);
	}
}


void WavFile_ReadRewind(TWavFile *WavFile)
{
	if(!WavFile)
		return;
	
	if(WavFile->Stream)
		fseek(WavFile->Stream, WavFile->DataOffset, SEEK_SET);
}
