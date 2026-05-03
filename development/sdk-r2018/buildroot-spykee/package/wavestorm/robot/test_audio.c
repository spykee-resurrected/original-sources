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
#include <unistd.h>
#include <signal.h>

#include <stdio.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/select.h>
#include <sys/time.h>
#include <errno.h>
#include <sys/soundcard.h>
#include <linux/videodev.h>
#include <time.h>
#include <sys/mman.h>
#include <libgen.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/ip.h>
#include <arpa/inet.h>

#include <Audio.h>
#include <CliParser.h>
#include <WavFile.h>

#include "pthread.h"

static FILE *File = NULL;
static int DoStop = 0;
static TWavFile *WavOut = NULL;
static char *OutputType = "wav";
static int fd_sock = -1;
static int length = 0;
static int SampleRate = 32000;
static int t_recorded = 0;
pthread_cond_t cond;
pthread_mutex_t mutex;

static void Handle_SIGINT(int sig)
{
	printf("SIGINT\n");
	pthread_mutex_lock(&mutex);
	DoStop = 1;
	pthread_cond_signal(&cond);
	pthread_mutex_unlock(&mutex);
}


static struct timeval tv_last = {0, 0};
static int AudioInCallback(BYTE *Buffer, int szBuffer, int BitsPerSample)
{
	struct timeval tv_now;
	int t_spent = 0;
	gettimeofday(&tv_now, NULL);
	t_spent = (int) ((tv_now.tv_usec - tv_last.tv_usec) / 1000 + (tv_now.tv_sec - tv_last.tv_sec) * 1000);
	printf("got %d samples in %dms\n", szBuffer, t_spent);
	tv_last.tv_sec = tv_now.tv_sec;
	tv_last.tv_usec = tv_now.tv_usec;
		
	t_recorded += (8*1000*szBuffer)/(SampleRate*BitsPerSample);
		
	if(strcmp(OutputType, "wav") == 0)
		WavFile_Write(WavOut, Buffer, szBuffer);
	else
		fwrite(Buffer, 1, szBuffer, File);
	
	if (fd_sock != -1) {
		send(fd_sock, Buffer, szBuffer, 0);	
	}
	
	if (length && t_recorded >= length) {
		pthread_mutex_lock(&mutex);
		DoStop = 1;
		pthread_cond_signal(&cond);
		pthread_mutex_unlock(&mutex);
	}
	
	return 0;
}


int Cmd_Record(int nArgs, char **Args)
{
	char *Device = NULL;
	char *Output = NULL;
	int nFrames, BitsPerSample = 16, szBuffer = 0;
	char *ip_dest = NULL;
	int ip_port = 0;
	TParser_Arg ArgParser[] = {
		{"-d",	"--device", "input device", "/dev/dsp", &Device, ARG_TYPE_STRING, 1},
		{"-o",	"--output", "output file", "file.raw", &Output, ARG_TYPE_STRING, 1},
		{"-t",	"--output-type", "output file type", "raw|wav", &OutputType, ARG_TYPE_STRING, 0},
		{"-s",	"--sample-rate", "capture sample rate", "32000", &SampleRate, ARG_TYPE_INT, 0},
		{"-b",	"--bits-per-sample", "capture bit depth", "8|16", &BitsPerSample, ARG_TYPE_INT, 0},
		{"-w",	"--buffer-size", "capture buffer size", "($samplerate / 4)", &szBuffer, ARG_TYPE_INT, 0},
		{"-r",	"--remote", "remote server ip address", "none", &ip_dest, ARG_TYPE_STRING, 0},
		{"-p",	"--port", "remote server port", "0", &ip_port, ARG_TYPE_INT, 0},
		{"-l",	"--length", "sound time (in ms)", "0", &length, ARG_TYPE_INT, 0},
		{NULL,	NULL,	NULL, NULL, 0, 0}
	};
	TAudioDevice *AudioIn = NULL;
	
	if(!Parser_GrabArgs(ArgParser, nArgs, Args))
		return 0;
	
	if(!szBuffer)
		szBuffer = SampleRate * (BitsPerSample / 8) / 4;
		
	if (ip_dest != NULL && ip_port != 0) {
    	struct sockaddr_in dest;
		fd_sock = socket(PF_INET, SOCK_DGRAM, 0);
		if (fd_sock == -1) {
			perror("socket:");
			exit(1);	
		}
		dest.sin_port = htons((short) ip_port);
		if (inet_aton(ip_dest, &dest.sin_addr) == -1) {
			fprintf(stderr, "Wrong dest ip");
			exit(1);	
		}
		dest.sin_family = AF_INET;
		if (connect(fd_sock, (struct sockaddr *) &dest, sizeof(struct sockaddr)) == -1) {
			perror("connect:");
			exit(1);
		}
	}
	
	
	printf("input device: %s\n", Device);
	printf("output file: %s\n", Output);
	printf("output type: %s\n", OutputType);
	printf("sample rate: %d\n", SampleRate);
	printf("bits per sample: %d\n", BitsPerSample);
	printf("buffer size: %d\n", szBuffer);
	
	pthread_cond_init(&cond, NULL);
	pthread_mutex_init(&mutex, NULL);
	
	signal(SIGINT, Handle_SIGINT);
	
	if(strcmp(OutputType, "wav") == 0)
	{
		WavOut = WavFile_WriteOpen(Output, WAVE_FORMAT_PCM, 1, SampleRate, BitsPerSample);
		if(!WavOut)
		{
			printf("error: opening file '%s'\n", Output);
			return 0;
		}
	}
	else
	{
		File = fopen(Output, "wb");
		if(!File)
		{
			printf("error: opening file '%s'\n", Output);
			return 0;
		}
	}
	
	nFrames = 0;
	AudioIn = Audio_In_Open(Device, SampleRate, BitsPerSample, szBuffer, AudioInCallback);
	
	if (!AudioIn)
		return 0;
	
	pthread_mutex_lock(&mutex);
	while (!DoStop) {
		pthread_cond_wait(&cond, &mutex);
	}
	pthread_mutex_unlock(&mutex);
		
	Audio_In_Close(AudioIn);
	
	if(strcmp(OutputType, "wav") == 0)
		WavFile_WriteClose(WavOut);
	else
		fclose(File);
	
	return 1;
}


static int AudioOutCallback(BYTE *Buffer, int szBuffer, int BitsPerSample)
{
	printf("-> %s()\n", __FUNCTION__);
	
	memset(Buffer, 0, szBuffer);
	if(File)
	{
		if(feof(File))
		{
			printf("end of input file\n");
			fclose(File);
			File = NULL;
			pthread_mutex_lock(&mutex);
			DoStop = 1;
			pthread_cond_signal(&cond);
			pthread_mutex_unlock(&mutex);
		}
		else
		{
			fread(Buffer, 1, szBuffer, File);
		}
	}
	
	return 0;
}

int Cmd_Play(int nArgs, char **Args)
{
	char *Device, *Output;
	int SampleRate = 32000, nFrames, BitsPerSample = 16, szBuffer = 0;
	TParser_Arg ArgParser[] = {
		{"-d",	"--device", "input device", "/dev/dsp", &Device, ARG_TYPE_STRING, 1},
		{"-i",	"--input", "input file (raw format)", "file.raw", &Output, ARG_TYPE_STRING, 1},
		{"-s",	"--sample-rate", "play sample rate", "32000", &SampleRate, ARG_TYPE_INT, 0},
		{"-b",	"--bits-per-sample", "play bit depth", "8|16", &BitsPerSample, ARG_TYPE_INT, 0},
		{"-w",	"--buffer-size", "play buffer size", "($samplerate / 4)", &szBuffer, ARG_TYPE_INT, 0},
		{NULL,	NULL,	NULL, NULL, 0, 0}
	};
	TAudioDevice *AudioOut = NULL;
	
	
	if(!Parser_GrabArgs(ArgParser, nArgs, Args))
		return 0;
	
	if(!szBuffer)
		szBuffer = SampleRate * (BitsPerSample / 8) / 4;
	
	printf("input device: %s\n", Device);
	printf("output file: %s\n", Output);
	printf("sample rate: %d\n", SampleRate);
	printf("bits per sample: %d\n", BitsPerSample);
	printf("buffer size: %d\n", szBuffer);
	
	signal(SIGINT, Handle_SIGINT);
	
	File = fopen(Output, "rb");
	if(!File)
	{
		printf("error: opening file '%s'\n", Output);
		return 0;
	}
	
	nFrames = 0;
	AudioOut = Audio_Out_Open(Device, SampleRate, BitsPerSample, szBuffer, AudioOutCallback);
	
	if (!AudioOut)
		return 0;
	
	pthread_mutex_lock(&mutex);
	while (!DoStop) {
		pthread_cond_wait(&cond, &mutex);
	}
	pthread_mutex_unlock(&mutex);
	
	Audio_Out_Close(AudioOut);
	if(File)
		fclose(File);
	
	return 1;
}


int main(int nArgs, char **Args)
{
	TParser_Command Commands[] = {
		{"record", Cmd_Record},
		{"play", Cmd_Play},
		
		{NULL, NULL}
	};
	
	return Parser_Exec(nArgs, Args, Commands);
}
