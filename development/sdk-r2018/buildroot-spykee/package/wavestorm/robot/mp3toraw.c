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
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

#include <MP3.h>
#include <TimeTools.h>


typedef struct
{
	FILE *File;
	int Closed;
}MP3PlayerInfo;

int WriteCallback(int *Buffer, int nsBuffer, void *Parameter)
{
	MP3PlayerInfo *pInfo = (MP3PlayerInfo*)Parameter;
	short Buffer16[2048];
	int i, k;
	
	
	i = 0;
	k = 0;
	while(i < nsBuffer)
	{
		Buffer16[i] = (short)Buffer[k];
		
		i++;
		k++;
		
		if(k >= sizeof(Buffer16)/sizeof(short))
		{
			fwrite(Buffer16, 1, k * sizeof(short), pInfo->File);
			k = 0;
		}
	}
	
	fwrite(Buffer16, 1, k * sizeof(short), pInfo->File);
	
	return 0;
}


void CloseCallback(void *Parameter)
{
	MP3PlayerInfo *pInfo = (MP3PlayerInfo*)Parameter;
	
	pInfo->Closed = 1;
}


int main(int nArgs, char **Args)
{
	char *Filename, Buffer[256];
	int SampleRate;
	void * Handle;
	FILE *File;
	MP3PlayerInfo Info;
	int TimeStart, TimeStop;
	
	
	if(nArgs != 3)
	{
		printf("Usage: %s <mp3file> <samplerate>\n", Args[0]);
		return 0;
	}
	Filename = Args[1];
	SampleRate = atoi(Args[2]);
	
	if(SampleRate != 6000
	&& SampleRate != 8000
	&& SampleRate != 11025
	&& SampleRate != 16000
	&& SampleRate != 22050
	&& SampleRate != 32000
	&& SampleRate != 48000
	&& SampleRate != 44100
	)
	{
		printf("error: invalid sample rate\n");
		return 0;
	}
	
	snprintf(Buffer, sizeof(Buffer) - 1, "%s.raw", Filename);
	File = fopen(Buffer, "wb");
	if(!File)
	{
		printf("error: opening '%s'\n", Buffer);
		return 0;
	}
	
	memset(&Info, 0, sizeof(Info));
	Info.File = File;
	Info.Closed = 0;
	
	TimeStart = Time_GetTick();
	
	Handle = MP3_Open(Filename, SampleRate, WriteCallback, CloseCallback, (void*)&Info);
	
	while(!Info.Closed)
		usleep(100*1000);
	
	TimeStop = Time_GetTick();
	
	MP3_Close(Handle);
	
	fclose(File);
	
	printf("elapsed time: %d\n", TimeStop - TimeStart);
	
	return 0;
}
