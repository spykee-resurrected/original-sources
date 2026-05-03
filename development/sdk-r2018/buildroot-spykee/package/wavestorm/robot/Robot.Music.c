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

#include <pthread.h>

#include <Types.h>
#include <Robot.h>
#include <Threads.h>
#include <MP3.h>
#include <SoundEngine.h>
#include <Log.h>
#include <TimeTools.h>

#include <Robot.Music.h>

/*
	MP3 music management
*/

typedef struct
{
	int DoStop;
	int Closed;
	void *StreamHandle;
	
}TMP3MusicInfo;

TMP3MusicInfo MusicInfo;
void *hMusicThread = NULL;

// ugly
extern int Event_MusicClosed;
extern int Mute;


void Music_Init(void)
{
	memset(&MusicInfo, 0, sizeof(TMP3MusicInfo));
	hMusicThread = NULL;
}


void Music_Cleanup(void)
{
	hMusicThread = NULL;
}


static int _Music_WriteCallback(int *Buffer, int nsBuffer, void *Parameter)
{
	int Result;
	
	
	// this is ugly, but it works...
	if(Mute)
		memset(Buffer, 0, nsBuffer * sizeof(int));
	
_retry_:
	if(MusicInfo.DoStop)
		return 0;
	
	Result = SoundEngine_Stream_Write(MusicInfo.StreamHandle, Buffer, nsBuffer, 0);
	if(!Result)
	{
		// retry later
		LOG_DEBUG("%s:%d:%s(): wait\n", __FILE__, __LINE__, __FUNCTION__);
		Time_Sleep(100);
		goto _retry_;
	}
	
	return 1;
}


static void _Music_CloseCallback(void *Parameter)
{
	TRACE();
	
	MusicInfo.Closed = 1;
}


static int _Music_Thread(void *hThread, void *Data)
{
	char *Filename = (char*)Data;
	void *MP3Handle = NULL;
	
	
	TRACE();
	
	// open stream with 1 second buffer
	LOG_DEBUG("opening soundengine stream\n");
	MusicInfo.StreamHandle = SoundEngine_Stream_Open(SOUND_SAMPLE_RATE);
	if(!MusicInfo.StreamHandle)
	{
		LOG_DEBUG("error: opening stream\n");
		goto _free_;
	}
	
	LOG_DEBUG("opening mp3 file\n");
	MP3Handle = MP3_Open(Filename, SOUND_SAMPLE_RATE, _Music_WriteCallback, _Music_CloseCallback, NULL);
	if(!MP3Handle)
	{
		LOG_DEBUG("error: opening mp3 file\n");
		goto _free_;
	}
	
	// wait until file is completly played
	while(1)
	{
		if(Thread_Slave_GetCloseEvent(hThread))
		{
			LOG_DEBUG("stopping music\n");
			MusicInfo.DoStop = 1;
			break;
		}
		
		// file was played
		if(MusicInfo.Closed)
		{
			// send event to console, only if stop was not requested
			LOG_DEBUG("music play terminated, prepare to send close event\n");
			Event_MusicClosed = 1;
			break;
		}
		
		Time_Sleep(100);
	}
	
	while(!MusicInfo.Closed)
	{
		LOG_DEBUG("waiting for music closed event\n");
		Time_Sleep(100);
	}
	MusicInfo.Closed = 0;
	
_free_:
	
	LOG_DEBUG("music: freeing memory\n");
	
	if(Filename)
	{
		free(Filename);
		Filename = NULL;
	}
	
	if(MP3Handle)
	{
		MP3_Close(MP3Handle);
		MP3Handle = NULL;
	}
	
	if(MusicInfo.StreamHandle)
	{
		SoundEngine_Stream_Close(MusicInfo.StreamHandle);
		MusicInfo.StreamHandle = NULL;
	}
	
	LOG_DEBUG("music stopped\n");
	
	return 0;
}


int Music_Play(char *Filename)
{
	if(!Filename)
		return 0;
	
	if(hMusicThread)
	{
		if(Thread_Master_WaitThreadTermination(hMusicThread, 0, 0))
		{
			Thread_Master_Close(hMusicThread);
			hMusicThread = NULL;
		}
		else
		{
			LOG_DEBUG("warning: music thread not ready !!!!!!!!!!!!\n");
			return 0;
		}
	}
	
	MusicInfo.DoStop = 0;
	hMusicThread = Thread_Master_Open(_Music_Thread, strdup(Filename));
	
	return 1;
}


void Music_Stop(void)
{
	if(hMusicThread)
	{
		Thread_Master_SetCloseEvent(hMusicThread);
		Thread_Master_WaitThreadTermination(hMusicThread, 10, 1);
		Thread_Master_Close(hMusicThread);
		hMusicThread = NULL;
	}
}
