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
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <linux/soundcard.h>
#include <sys/ioctl.h>

#include <Audio.h>
#include <Threads.h>
#include <Log.h>

#include "misc.h"

#define DEFAULT_AUDIO_DEVICE	"/dev/dsp"


int Audio_In_Callback(void *hThread, void *Data)
{
	TAudioDevice *AudioIn = (TAudioDevice*)Data;
	int Result;
	BYTE *Buffer = NULL;
	
	
	Buffer = malloc(AudioIn->szBuffer);
	
	while(1)
	{
		if(Thread_Slave_GetCloseEvent(hThread))
			break;
		
		Result = read(AudioIn->FD, Buffer, AudioIn->szBuffer);
		
		if(Result == -1)
		{
			LOG_DEBUG("error: read(): %s\n", strerror(errno));
			goto _end_;
		}
		
		//LOG_DEBUG("read: %d\n", Result);
		
		AudioIn->Callback(Buffer, Result, AudioIn->BitsPerSamples);
	}
	
_end_:
	if(Buffer)
		free(Buffer);
	
	return 0;
}


void Audio_In_Close(TAudioDevice *Device)
{
	TRACE();
	
	if(!Device)
		return;
	
	Thread_Master_SetCloseEvent(Device->hThread);
	Thread_Master_WaitThreadTermination(Device->hThread, 10, 1);
	Thread_Master_Close(Device->hThread);
	
	if(Device->FD != -1)
	{
		ioctl(Device->FD, SNDCTL_DSP_RESET, 0);
		close(Device->FD);
	}
	
	free(Device);
}


TAudioDevice * Audio_In_Open(char *Device, int SampleRate, int BitsPerSamples, int szBuffer, ProcessAudioSamples Callback)
{
	TAudioDevice *AudioIn;
	int FD, Format, OldValue, Stereo = 0;
	
	
	TRACE();
	
	if(!SampleRate || !BitsPerSamples || !szBuffer || !Callback)
		return NULL;
	
	if(!Device)
		Device = DEFAULT_AUDIO_DEVICE;
	
	switch(BitsPerSamples)
	{
		case 8:
		{
			Format = AFMT_U8;
			break;
		}
		
		case 16:
		{
			Format = AFMT_S16_LE;
			break;
		}
		
		default:
		{
			LOG_DEBUG("error: invalid bits per sample\n");
			return NULL;
		}
	}
	
	FD = open(Device, O_RDONLY);
	if(FD == -1)
	{
		LOG_DEBUG("error: open(): %s\n", strerror(errno));
		return NULL;
	}
	
	set_cloexec_flag(FD, 1);
	
	/*
	if(ioctl(FD, SNDCTL_DSP_GETFMTS, &Format) < 0)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_GETFMTS): %s\n", strerror(errno));
		return NULL;
	}
	*/
	
	// suspend the application until all samples have been played
	if(ioctl(FD, SNDCTL_DSP_SYNC, NULL) < 0)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_SYNC): %s\n", strerror(errno));
		close(FD);
		return NULL;
	}
	
	// ioctl & oss drivers implementations are buggy, so don't trust ioctl return code
	OldValue = Format;
	if(ioctl(FD, SNDCTL_DSP_SETFMT, &Format) < 0)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_SETFMT): %s\n", strerror(errno));
		close(FD);
		return NULL;
	}
	if(OldValue != Format)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_SETFMT) changed format from %d to %d\n", OldValue, Format);
		close(FD);
		return NULL;
	}
	
	OldValue = BitsPerSamples;
	if(ioctl(FD, SNDCTL_DSP_SAMPLESIZE, &BitsPerSamples) < 0)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_SAMPLESIZE): %s\n", strerror(errno));
		close(FD);
		return NULL;
	}
	if(OldValue != BitsPerSamples)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_SAMPLESIZE) changed sample size from %d to %d\n", OldValue, BitsPerSamples);
		close(FD);
		return NULL;
	}
	
	OldValue = Stereo;
	if(ioctl(FD, SNDCTL_DSP_STEREO, &Stereo) < 0)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_STEREO): %s\n", strerror(errno));
		close(FD);
		return NULL;
	}
	if(OldValue != Stereo)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_STEREO) changed stereo from %d to %d\n", OldValue, Stereo);
		close(FD);
		return NULL;
	}
	
	OldValue = SampleRate;
	if(ioctl(FD, SNDCTL_DSP_SPEED, &SampleRate) < 0)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_SPEED): %s\n", strerror(errno));
		close(FD);
		return NULL;
	}
	if(OldValue != SampleRate)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_SPEED) changed sample rate from %d to %d\n", OldValue, SampleRate);
		close(FD);
		return NULL;
	}
	
	OldValue = szBuffer;
	if(ioctl(FD, SNDCTL_DSP_GETBLKSIZE, &szBuffer) < 0)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_GETBLKSIZE): %s\n", strerror(errno));
		close(FD);
		return NULL;
	}
	if(OldValue != szBuffer)
	{
		LOG_DEBUG("warning: audio driver buffer size is %d, requested size was %d\n", szBuffer, OldValue);
		szBuffer = OldValue;
	}
	
	AudioIn = malloc(sizeof(TAudioDevice));
	memset(AudioIn, 0, sizeof(TAudioDevice));
	
	AudioIn->FD = FD;
	AudioIn->szBuffer = szBuffer;
	AudioIn->SampleRate = SampleRate;
	AudioIn->BitsPerSamples = BitsPerSamples;
	AudioIn->Stereo = Stereo;
	AudioIn->Callback = Callback;
	
	AudioIn->hThread = Thread_Master_Open(Audio_In_Callback, AudioIn);
	
	return AudioIn;
}



int Audio_Out_Callback(void *hThread, void *Data)
{
	TAudioDevice *AudioOut = (TAudioDevice*)Data;
	int Result;
	BYTE *Buffer = NULL;
	
	
	Buffer = malloc(AudioOut->szBuffer);
	memset(Buffer, 0, AudioOut->szBuffer);
	
	while(1)
	{
		if(Thread_Slave_GetCloseEvent(hThread))
			break;
		
		AudioOut->Callback(Buffer, AudioOut->szBuffer, AudioOut->BitsPerSamples);
		
		Result = write(AudioOut->FD, Buffer, AudioOut->szBuffer);
		if(Result == -1)
		{
			LOG_DEBUG("error: write(): %s\n", strerror(errno));
			goto _end_;
		}
	}
	
_end_:
	if(Buffer)
		free(Buffer);
	
	return 0;
}


void Audio_Out_Close(TAudioDevice *Device)
{
	TRACE();
	
	
	if(!Device)
		return;
	
	Thread_Master_SetCloseEvent(Device->hThread);
	Thread_Master_WaitThreadTermination(Device->hThread, 10, 1);
	Thread_Master_Close(Device->hThread);
	
	if(Device->FD != -1)
	{
		ioctl(Device->FD, SNDCTL_DSP_RESET, 0);
		close(Device->FD);
	}
	
	free(Device);
}


TAudioDevice * Audio_Out_Open(char *Device, int SampleRate, int BitsPerSamples, int szBuffer, ProcessAudioSamples Callback)
{
	TAudioDevice *AudioOut;
	int FD, Format, OldValue, Stereo = 0;
	
	
	TRACE();
	
	if(!SampleRate || !BitsPerSamples || !szBuffer || !Callback)
		return NULL;
	
	if(!Device)
		Device = DEFAULT_AUDIO_DEVICE;
	
	switch(BitsPerSamples)
	{
		case 8:
		{
			Format = AFMT_U8;
			break;
		}
		
		case 16:
		{
			Format = AFMT_S16_LE;
			break;
		}
		
		default:
		{
			LOG_DEBUG("error: invalid bits per sample\n");
			return NULL;
		}
	}
	
	FD = open(Device, O_WRONLY);
	if(FD == -1)
	{
		LOG_DEBUG("error: open(): %s\n", strerror(errno));
		return NULL;
	}
	
	set_cloexec_flag(FD, 1);
	
	/*
	if(ioctl(FD, SNDCTL_DSP_GETFMTS, &Format) < 0)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_GETFMTS): %s\n", strerror(errno));
		return NULL;
	}
	*/
	
	// suspend the application until all samples have been played
	if(ioctl(FD, SNDCTL_DSP_SYNC, NULL) < 0)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_SYNC): %s\n", strerror(errno));
		close(FD);
		return NULL;
	}
	
	// ioctl & oss drivers implementations are buggy, so don't trust ioctl return code
	OldValue = Format;
	if(ioctl(FD, SNDCTL_DSP_SETFMT, &Format) < 0)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_SETFMT): %s\n", strerror(errno));
		close(FD);
		return NULL;
	}
	if(OldValue != Format)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_SETFMT) changed format from %d to %d\n", OldValue, Format);
		close(FD);
		return NULL;
	}
	
	OldValue = BitsPerSamples;
	if(ioctl(FD, SNDCTL_DSP_SAMPLESIZE, &BitsPerSamples) < 0)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_SAMPLESIZE): %s\n", strerror(errno));
		close(FD);
		return NULL;
	}
	if(OldValue != BitsPerSamples)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_SAMPLESIZE) changed sample size from %d to %d\n", OldValue, BitsPerSamples);
		close(FD);
		return NULL;
	}
	
#ifndef EMBEDDED
	OldValue = Stereo;
	if(ioctl(FD, SNDCTL_DSP_STEREO, &Stereo) < 0)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_STEREO): %s\n", strerror(errno));
		close(FD);
		return NULL;
	}
	if(OldValue != Stereo)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_STEREO) changed stereo from %d to %d\n", OldValue, Stereo);
		close(FD);
		return NULL;
	}
	
	OldValue = SampleRate;
	if(ioctl(FD, SNDCTL_DSP_SPEED, &SampleRate) < 0)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_SPEED): %s\n", strerror(errno));
		close(FD);
		return NULL;
	}
	if(OldValue != SampleRate)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_SPEED) changed sample rate from %d to %d\n", OldValue, SampleRate);
		close(FD);
		return NULL;
	}
#endif
	
	OldValue = szBuffer;
	if(ioctl(FD, SNDCTL_DSP_GETBLKSIZE, &szBuffer) < 0)
	{
		LOG_DEBUG("error: ioctl(SNDCTL_DSP_GETBLKSIZE): %s\n", strerror(errno));
		close(FD);
		return NULL;
	}
	if(OldValue != szBuffer)
	{
		LOG_DEBUG("warning: audio driver buffer size is %d, requested size was %d\n", szBuffer, OldValue);
		szBuffer = OldValue;
	}
	
	AudioOut = malloc(sizeof(TAudioDevice));
	memset(AudioOut, 0, sizeof(TAudioDevice));
	
	AudioOut->FD = FD;
	AudioOut->szBuffer = szBuffer;
	AudioOut->SampleRate = SampleRate;
	AudioOut->BitsPerSamples = BitsPerSamples;
	AudioOut->Stereo = Stereo;
	AudioOut->Callback = Callback;
	
	AudioOut->hThread = Thread_Master_Open(Audio_Out_Callback, AudioOut);
	
	return AudioOut;
}
