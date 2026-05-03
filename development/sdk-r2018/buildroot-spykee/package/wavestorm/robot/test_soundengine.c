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

#include <SoundEngine.h>
#include <Macros.h>


FILE *File = NULL;
int SoundBuffer[2048];
int nsSoundBuffer = 0;


int ProcessStream(void * Channel)
{
	char Buffer[2048];
	int Result, nsCopy, szRead;
	
	
	if(nsSoundBuffer >= sizeof(SoundBuffer)/sizeof(int))
	{
		goto _retry_;
	}
	else
	{
		if(feof(File))
		{
			printf("feof\n");
			return 0;
		}
		
		nsCopy = sizeof(SoundBuffer)/sizeof(int) - nsSoundBuffer;
		
		szRead = fread(Buffer, 1, MIN(sizeof(Buffer), (nsCopy * sizeof(short))), File);
		nsCopy = szRead / sizeof(short);
		
		// convert to int
		{
			short *pBuf = (short*)Buffer;
			int i;
			
			for(i=0;i<nsCopy;i++)
				SoundBuffer[nsSoundBuffer + i] = (int)*pBuf++;
		}
		nsSoundBuffer += nsCopy;
		
_retry_:
		
		Result = SoundEngine_Stream_Write(Channel, SoundBuffer, nsSoundBuffer, 1);
		if(!Result)
		{
			// retry later
			usleep(100*1000);
			goto _retry_;
		}
		
		// buffer flushed
		nsSoundBuffer = 0;
	}
	
	return 1;
}


char AudioOutputDevice[] = "/dev/dsp";

int main(void)
{
	void *s0, *s1;
	
	
	File = fopen("sarko-2ch.mp3.raw", "rb");
	if(!File)
		return 0;
	
	SoundEngine_Open(AudioOutputDevice, 16000, 8);
	
	
	s0 = SoundEngine_Sound_OpenRawFile("jump-16b-16000Hz.raw");
	s1 = SoundEngine_Stream_Open(4000);
	
//_again_:
	usleep(200*1000);
	//SoundEngine_Sound_Play(s0);
	
	usleep(500*1000);
	
	while(1)
	{
		ProcessStream(s1);
		usleep(65*1000);
	}
	
	/*
	ProcessStream(s1);
	usleep(10*1000);
	ProcessStream(s1);
	usleep(10*1000);
	ProcessStream(s1);
	usleep(10*1000);
	*/
	
	/*
	Time_Sleep(100);
	SoundEngine_Sound_Play(s0);
	Time_Sleep(100);
	SoundEngine_Sound_Play(s0);
	Time_Sleep(100);
	SoundEngine_Sound_Play(s0);
	Time_Sleep(100);
	SoundEngine_Sound_Play(s0);
	Time_Sleep(100);
	SoundEngine_Sound_Play(s0);
	Time_Sleep(100);
	SoundEngine_Sound_Play(s0);
	Time_Sleep(100);
	SoundEngine_Sound_Play(s0);
	Time_Sleep(100);
	SoundEngine_Sound_Play(s0);
	*/
	
	sleep(5);
	//goto _again_;
	
	/*
	SoundEngine_Sound_Play(Handle);
	Time_Sleep(2000);
	SoundEngine_Sound_Play(Handle);
	Time_Sleep(2000);
	SoundEngine_Sound_Play(Handle);
	Time_Sleep(2000);
	SoundEngine_Sound_Close(Handle);
	*/
	
	SoundEngine_Sound_Close(s0);
	SoundEngine_Stream_Close(s1);
	
	SoundEngine_Close();
	
	return 0;
}

/*
void main ()
{
   //init FMOD sound system
   FSOUND_Init (44100, 32, 0);

   //load and play sample
   handle=FSOUND_Stream_Open("sample.mp3",0, 0, 0);
   FSOUND_Stream_Play (0,handle);

   //wait until the users hits a key to end the app
   while (!_kbhit())
   {
   }

   //clean up
   FSOUND_Stream_Close(handle);
   FSOUND_Close();
}
*/
