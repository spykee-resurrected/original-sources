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

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>


#include <Types.h>
#include <VideoDevice.h>

int DoStop = 0;

static void signal_handler(int sig)
{
	fprintf(stderr, "Aborted by signal %s...\n", strsignal(sig));
	DoStop = 1;
}


int Image_SaveRaw(char *Filename, BYTE *Buffer, int szBuffer)
{
	FILE *File;
	
	File = fopen(Filename, "wb");
	if(!File)
		return 0;
	
	fwrite(Buffer, 1, szBuffer, File);
	
	fclose(File);
	
	return 1;
}


int main(int nArgs, char **Args)
{
	TVideoDevice *VideoDevice;
	char Buffer[256], *Prefix, *Device;
	int iFrame, szJPEGFrame;
	int tStart, tStop;
	BYTE b0, b1, *JPEGFrame, *Frame;
	
	
	if(nArgs != 3)
	{
		printf("usage: %s <video-device> <file-prefix>\n", Args[0]);
		return 0;
	}
	Device = Args[1];
	Prefix = Args[2];
	
	
	signal(SIGPIPE, SIG_IGN);
	signal(SIGINT, signal_handler);
	signal(SIGTERM, signal_handler);
	signal(SIGABRT, signal_handler);
	
	
	VideoDevice = Video_Init(Device, IMAGE_MODE_RGB24);
	if(!VideoDevice)
	{
		printf("Video_Init() failed\n");
		return 0;
	}
	
	sleep(1);
	
	tStart = time(NULL);
	
	iFrame = 0;
	while(!DoStop)
	{
		Frame = Video_NextFrame(VideoDevice);
		if(DoStop)
			break;
		
		b0 = Frame[0];
		b1 = Frame[1];
		szJPEGFrame = ((int)b0 + 256 * (int)b1) * 8;
		JPEGFrame = &Frame[2];
		
		if(JPEGFrame[0] != 0xff && JPEGFrame[1] != 0xD8)
		{
			printf("error: not a valid jpeg file\n");
		}
		else
		{
			snprintf(Buffer, sizeof(Buffer) - 1, "%s-%06d.jpg", Prefix, iFrame);
			
			Image_SaveRaw(Buffer, JPEGFrame, szJPEGFrame);
			
			printf("captured %d bytes to file '%s'\n", szJPEGFrame, Buffer);
		}
		
		iFrame++;
	}
	
	Video_Close(VideoDevice);
	
	tStop = time(NULL);
	{
		int iFps, iFpms;
		
		iFps = iFrame / (tStop - tStart);
		iFpms = ((1000 * iFrame) / (tStop - tStart)) - 1000 * iFps;
		printf("stats: %d frames captured in %d s, %d.%03d fps\n", iFrame, tStop-tStart, iFps, iFpms);
	}
	
	
	return 0;
}
