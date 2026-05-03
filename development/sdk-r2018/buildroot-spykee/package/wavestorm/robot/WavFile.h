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

#ifndef _INC_WAV_FILE_H_
#define _INC_WAV_FILE_H_

#include <Types.h>

#ifndef WAVE_FORMAT_PCM
#define WAVE_FORMAT_PCM		0x0001 		/* Microsoft PCM format */
#endif
#ifndef WAVE_FORMAT_ALAW
#define WAVE_FORMAT_ALAW	0x0006		/* Microsoft Corporation */
#endif
#ifndef WAVE_FORMAT_MULAW
#define WAVE_FORMAT_MULAW	0x0007		/* Microsoft Corporation */
#endif

typedef struct
{
	// file infos
	FILE *	Stream;
	//unsigned char Mode;
	int		FileSize;			// full size of audio file
	
	// Wave infos
	int		FormatTag;
	int		nChannels;
	int		SampleRate;
	int		BitsPerSec;
	int		BytesPerSample;
	int		BitsPerSample;
	
	// misc infos
	int		DataOffset;			// offset of the first audio sample
	int		nDataSamples;		// number of samples in file considering BitsPerSample and nChannels
	int		DataSize;			// full size of audio samples into file (= file size - header size)
	
}TWavFile;


TWavFile *	WavFile_WriteOpen(char * Filename, int FormatTag, int nChannels, int SampleRate, int BitsPerSample);
int			WavFile_Write(TWavFile *WavFile, BYTE *Buffer, int szBuffer);
void		WavFile_WriteClose(TWavFile *WavFile);

TWavFile *	WavFile_ReadOpen(char * Filename);
int			WavFile_Read(TWavFile *WavFile, BYTE *Buffer, int szBuffer);
void		WavFile_ReadRewind(TWavFile *WavFile);
void		WavFile_ReadClose(TWavFile *WavFile);

#endif
