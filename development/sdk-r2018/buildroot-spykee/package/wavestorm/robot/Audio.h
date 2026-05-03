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

#ifndef _INC_AUDIO_H_
#define _INC_AUDIO_H_

#include <Types.h>

typedef int (*ProcessAudioSamples)(BYTE *Buffer, int szBuffer, int BitsPerSamples);

typedef struct
{
	int FD;
	int szBuffer;
	
	int SampleRate;
	int BitsPerSamples;
	int Stereo;
	
	ProcessAudioSamples Callback;
	
	void *hThread;	// thread handle
	
}TAudioDevice;


void			Audio_Out_Close(TAudioDevice *Device);
TAudioDevice *	Audio_Out_Open(char *Device, int SampleRate, int BitsPerSamples, int szBuffer, ProcessAudioSamples Callback);

void			Audio_In_Close(TAudioDevice *Device);
TAudioDevice *	Audio_In_Open(char *Device, int SampleRate, int BitsPerSamples, int szBuffer, ProcessAudioSamples Callback);

#endif
