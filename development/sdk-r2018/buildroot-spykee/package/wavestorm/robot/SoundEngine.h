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

#ifndef _INC_SOUND_ENGINE_H_
#define _INC_SOUND_ENGINE_H_

#include "Types.h"

typedef struct
{
	DWORD	Type;
	
	int *	SoundBuffer;
	int		nsSoundBuffer;	// number of samples in soundbuffer, = sizeof(SoundBuffer) / sizeof(int)
	int		nsFilled;		// for stream type only, the number of samples filled in buffer
} TSE_Handle;


void	SoundEngine_Init(void);
void	SoundEngine_Cleanup(void);

int		SoundEngine_Open(char *Device, int SampleRate, int MaxSoftwareChannels);
void	SoundEngine_Close();
/* only close if they are no sound being played */
void 	SoundEngine_Try_Close(void);


/* read 16 bits raw sound file */
TSE_Handle *	SoundEngine_Sound_OpenRawFile(char *Filename);
TSE_Handle *	SoundEngine_Sound_OpenRawMemory(int *Buffer, int nsBuffer);
void	SoundEngine_Sound_Close(TSE_Handle *Handle);
void	SoundEngine_Sound_Play(TSE_Handle *Handle);
void	SoundEngine_Sound_Play_Repeat(TSE_Handle *Handle, int Repeat);

/* process stream playing */
TSE_Handle *SoundEngine_Stream_Open(int nsBuffer);
void	SoundEngine_Stream_Close(TSE_Handle *Handle);
int		SoundEngine_Stream_Write(TSE_Handle *Handle, int *Buffer, int nsBuffer, int Overlapp);

#endif
