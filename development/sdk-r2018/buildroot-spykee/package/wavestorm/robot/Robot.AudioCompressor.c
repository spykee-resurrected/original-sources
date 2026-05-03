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

#include <Robot.AudioCompressor.h>
#include <SoundConvert.h>
#include <Log.h>
#include <Macros.h>


int AudioCompressor_DecompressFrame(BYTE *BufferIn, int lBufferIn, BYTE *BufferOut, int lBufferOut)
{
	static BYTE Raw16bBuffer[SOUND_SAMPLE_RATE * 2];
	int nCopy;
	
	
	// number of mulaw sample to copy
	nCopy = MIN(lBufferIn, sizeof(Raw16bBuffer) / 2);
	
	if(nCopy != lBufferIn)
		LOG_DEBUG("warning: to many mulaw samples\n");
	
	if(lBufferOut <= nCopy * 4)
	{
		LOG_DEBUG("warning: netbuffer overflow\n");
		nCopy = lBufferOut / 4;
	}
	
	SoundConvert_MuLawTo16Bits(BufferIn, Raw16bBuffer, nCopy);
	
	{
		short *pIn, *pInMax, *pOut;
		
		
		pIn = (short*)&Raw16bBuffer[0];
		pInMax = pIn + nCopy;
		pOut = (short*)&BufferOut[0];
		while(pIn < pInMax)
		{
			*pOut++ = *pIn;
			*pOut++ = *pIn;
			pIn++;
		}
	}
	
	return nCopy * 4;
}


int AudioCompressor_CompressFrame(BYTE *BufferIn, int lBufferIn, BYTE *BufferOut, int lBufferOut)
{
	static BYTE MuLawBuffer[SOUND_SAMPLE_RATE];
	int nCopy;
	
	
	// first copy to temporary buffer
	nCopy = MIN(lBufferIn / 2, sizeof(MuLawBuffer));
	SoundConvert_16BitsToMuLaw(BufferIn, MuLawBuffer, nCopy * 2);
	
	// then downsample to 8kHz in out buffer
	if(nCopy > lBufferOut * 2)
	{
		LOG_DEBUG("warning: not enough space\n");
		nCopy = lBufferOut * 2;
	}
	
	{
		BYTE *pIn, *pInMax, *pOut;
		
		
		pIn = &MuLawBuffer[0];
		pInMax = pIn + nCopy;
		pOut = &BufferOut[0];
		while(pIn < pInMax)
		{
			*pOut = *pIn;
			pIn += 2;
			pOut++;
		}
	}
	return nCopy / 2;
}
