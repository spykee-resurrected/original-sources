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
#include <errno.h>

#include <CliParser.h>
#include <Strings.h>

#include "misc.h"


#define HIGH_BYTE(u)	(((u)&0xff00) >> 8)
#define LOW_BYTE(u)		((u)&0x00ff)

#define DEFAULT_MIXER_DEVICE	"/dev/mixer"
#define DEFAULT_DSP_DEVICE      "/dev/dsp"

int Cmd_List(int nArgs, char **Args)
{
	char *Device = DEFAULT_MIXER_DEVICE;
	TParser_Arg ArgParser[] = {
		{"-d",	"--device",	"mixer device", "/dev/mixerX", &Device, ARG_TYPE_STRING, 0},
		{NULL,	NULL,	NULL, NULL, 0, 0}
	};
	int MixerFD = -1, Volume;
	
	
	if(!Parser_GrabArgs(ArgParser, nArgs, Args))
		return 0;
	
	printf("opening device %s\n", Device);
	MixerFD = open(Device, O_RDWR, 0);
	if(MixerFD == -1)
	{
		perror(Device);
		return 0;
	}
	
	set_cloexec_flag(MixerFD, 1);
	
	Volume = -1;
	if(ioctl(MixerFD, SOUND_MIXER_READ_VOLUME, &Volume) == -1)
	{
		/* Mixer capability is not available - handle this gracefully ... */
		perror("SOUND_MIXER_READ_VOLUME");
		close(MixerFD);
		return 0;
	}
	printf("main volume: %d,%d\n", HIGH_BYTE(Volume), LOW_BYTE(Volume));
	
	Volume = -1;
	if(ioctl(MixerFD, SOUND_MIXER_READ_PCM, &Volume) == -1)
	{
		/* Mixer capability is not available - handle this gracefully ... */
		perror("SOUND_MIXER_READ_PCM");
		close(MixerFD);
		return 0;
	}
	printf("pcm volume: %d,%d\n", HIGH_BYTE(Volume), LOW_BYTE(Volume));
	
	close(MixerFD);
	
	return 1;
}


int Cmd_SetVolume(int nArgs, char **Args)
{
	char *Device = DEFAULT_MIXER_DEVICE;
	char *ChannelList = NULL;
	int Volume;
	TParser_Arg ArgParser[] = {
		{"-d",	"--device",		"mixer device", "/dev/mixerX", &Device, ARG_TYPE_STRING, 0},
		{"-c",	"--channel",	"mixer channel", "pcm,main,...|all", &ChannelList, ARG_TYPE_STRING, 1},
		{"-v",	"--volume",		"channel volume, 0 <= v <= 100", "50", &Volume, ARG_TYPE_INT, 1},
		{NULL,	NULL,	NULL, NULL, 0, 0}
	};
	int MixerFD = -1, VolumeMask;
	int i, n;
	char **Array, *Channel;
	
	
	if(!Parser_GrabArgs(ArgParser, nArgs, Args))
		return 0;
	
	//printf("opening device %s\n", Device);
	MixerFD = open(Device, O_RDWR, 0);
	if(MixerFD == -1)
	{
		perror(Device);
		return 0;
	}
	set_cloexec_flag(MixerFD, 1);
	
	if(Volume < 0)
		Volume = 0;
	if(Volume > 100)
		Volume = 100;
	
	// set stereo volume
	VolumeMask = Volume | (Volume << 8);
	
	Array = String_Split(ChannelList, ',', &n);
	for(i=0;i<n;i++)
	{
		Channel = Array[i];
		
		if(strcmp(Channel, "main") == 0 || strcmp(Channel, "all") == 0)
		{
			if(ioctl(MixerFD, SOUND_MIXER_WRITE_VOLUME, &VolumeMask) == -1)
			{
				perror("SOUND_MIXER_WRITE_VOLUME");
				close(MixerFD);
				return 0;
			}
			continue;
		}
		if(strcmp(Channel, "pcm") == 0 || strcmp(Channel, "all") == 0)
		{
			if(ioctl(MixerFD, SOUND_MIXER_WRITE_PCM, &VolumeMask) == -1)
			{
				perror("SOUND_MIXER_WRITE_PCM");
				close(MixerFD);
				return 0;
			}
			continue;
		}
	}
	
	close(MixerFD);
	
	return 1;
}


int Cmd_SetSampleRate(int nArgs, char **Args)
{
	char *Device = DEFAULT_DSP_DEVICE;
	int Rate;
	TParser_Arg ArgParser[] = {
		{"-d",	"--device",		"dsp device", "/dev/dspX", &Device, ARG_TYPE_STRING, 0},
		{"-r",	"--rate",		"sample rate", "16000", &Rate, ARG_TYPE_INT, 1},
		{NULL,	NULL,	NULL, NULL, 0, 0}
	};
	int DspFD = -1;
	
	if(!Parser_GrabArgs(ArgParser, nArgs, Args))
		return 0;
	
	//printf("opening device %s\n", Device);
	DspFD = open(Device, O_RDWR, 0);
	if(DspFD == -1)
	{
		perror(Device);
		return 0;
	}
	set_cloexec_flag(DspFD, 1);
	
	if(Rate < 0)
		Rate = 0;
	if(Rate > 48000)
		Rate = 48000;
	
	
	if(ioctl(DspFD, SNDCTL_DSP_SPEED, &Rate) == -1)
	{
		perror("SOUND_DSP_SPEED");
		close(DspFD);
		return 0;
	}
	
	close(DspFD);
	
	return 1;
}

int main(int nArgs, char **Args)
{
	TParser_Command Commands[] = {
		{"list", Cmd_List},
		{"set-volume", Cmd_SetVolume},
		{"set-samplerate", Cmd_SetSampleRate},
		{NULL, NULL}
	};
	
	return Parser_Exec(nArgs, Args, Commands);
}
