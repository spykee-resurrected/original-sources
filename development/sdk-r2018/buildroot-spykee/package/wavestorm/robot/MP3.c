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
#include <unistd.h>

#include <mad.h>
#include <pthread.h>

#include <Threads.h>
#include <Log.h>

#define MP3_STREAM_BUFFER_SIZE	4096

typedef struct
{
	mad_fixed_t Ratio;
	mad_fixed_t Step;
	mad_fixed_t Last;
	
}TResampleCtx;

typedef int (*MP3WriteCallback)(int *Buffer, int nsBuffer, void *Parameter);
typedef void (*MP3CloseCallback)(void *Parameter);

typedef struct
{
	int TargetSampleRate;
	FILE *File;
	MP3WriteCallback WriteCallback;
	MP3CloseCallback CloseCallback;
	void *Parameter;
	struct mad_decoder Decoder;
	
	TResampleCtx ResampleLeftCtx;
	TResampleCtx ResampleRightCtx;
	mad_fixed_t *ResampleLeft;
	mad_fixed_t *ResampleRight;
	int ResampleInitOK;
	
	BYTE StreamBuffer[MP3_STREAM_BUFFER_SIZE];
	int lStreamBuffer;
	
	int FirstFrame;
	
	void *hThread;
	
}TMP3Handle;

/*
	Resample, specific to libmad
*/

#define MAX_RESAMPLEFACTOR	6

int Resample_Init(TResampleCtx *Ctx, unsigned int FromRate, unsigned int ToRate)
{
	mad_fixed_t Ratio;
	
	if(!ToRate)
		return 0;
	
	Ratio = mad_f_div(FromRate, ToRate);
	if(Ratio <= 0 || Ratio > MAX_RESAMPLEFACTOR * MAD_F_ONE)
		return 0;
	
	Ctx->Ratio = Ratio;
	Ctx->Step = 0;
	Ctx->Last = 0;
	
	return 1;
}


int Resample_Block(TResampleCtx *Ctx, int nSamples, mad_fixed_t const *FromSamples, mad_fixed_t *ToSamples)
{
	mad_fixed_t const *pEnd, *pBegin;
	
	
	// This resampling algorithm is based on a linear interpolation, which is
	// not at all the best sounding but is relatively fast and efficient.
	//
	// A better algorithm would be one that implements a bandlimited
	// interpolation.
	
	
	if(Ctx->Ratio == MAD_F_ONE)
	{
		memcpy(ToSamples, FromSamples, nSamples * sizeof(mad_fixed_t));
		return nSamples;
	}
	
	pEnd = FromSamples + nSamples;
	pBegin = ToSamples;
	
	if(Ctx->Step < 0)
	{
		Ctx->Step = mad_f_fracpart(-Ctx->Step);
		
		while(Ctx->Step < MAD_F_ONE)
		{
			*ToSamples++ = Ctx->Step ? Ctx->Last + mad_f_mul(*FromSamples - Ctx->Last, Ctx->Step) : Ctx->Last;
			
			Ctx->Step += Ctx->Ratio;
			if(((Ctx->Step + 0x00000080L) & 0x0fffff00L) == 0)
				Ctx->Step = (Ctx->Step + 0x00000080L) & ~0x0fffffffL;
		}
		
		Ctx->Step -= MAD_F_ONE;
	}
	
	while(pEnd - FromSamples > 1 + mad_f_intpart(Ctx->Step))
	{
		FromSamples += mad_f_intpart(Ctx->Step);
		Ctx->Step = mad_f_fracpart(Ctx->Step);
		
		*ToSamples++ = Ctx->Step ? *FromSamples + mad_f_mul(FromSamples[1] - FromSamples[0], Ctx->Step) : *FromSamples;
		
		Ctx->Step += Ctx->Ratio;
		if(((Ctx->Step + 0x00000080L) & 0x0fffff00L) == 0)
			Ctx->Step = (Ctx->Step + 0x00000080L) & ~0x0fffffffL;
	}
	
	if(pEnd - FromSamples == 1 + mad_f_intpart(Ctx->Step))
	{
		Ctx->Last = pEnd[-1];
		Ctx->Step = -Ctx->Step;
	}
	else
	{
		Ctx->Step -= mad_f_fromint(pEnd - FromSamples);
	}
	
	return ToSamples - pBegin;
}


/*
	MP3 decoding callbacks
*/

static enum mad_flow MAD_Error_Callback(void *Data, struct mad_stream *Stream, struct mad_frame *Frame)
{
	TMP3Handle *Handle = (TMP3Handle*)Data;
	
	LOG_DEBUG("error: decoding error 0x%04x (%s) at byte offset %u\n", Stream->error, mad_stream_errorstr(Stream), (char*)Stream->this_frame - (char*)&Handle->StreamBuffer[0]);
	
	// return MAD_FLOW_BREAK here to stop decoding (and propagate an error)
	
	//return MAD_FLOW_BREAK;
	return MAD_FLOW_CONTINUE;
}


static inline signed int scale(mad_fixed_t sample)
{
	/* round */
	sample += (1L << (MAD_F_FRACBITS - 16));
	
	/* clip */
	if(sample >= MAD_F_ONE)
		sample = MAD_F_ONE - 1;
	else if(sample < -MAD_F_ONE)
		sample = -MAD_F_ONE;
	
	/* quantize */
	return sample >> (MAD_F_FRACBITS + 1 - 16);
}


static enum mad_flow MAD_Input_Callback(void *Data, struct mad_stream *Stream)
{
	TMP3Handle *Handle = (TMP3Handle*)Data;
	int szRead;
	
	
	if(Thread_Slave_GetCloseEvent(Handle->hThread))
		return MAD_FLOW_STOP;
	
	if(feof(Handle->File))
		return MAD_FLOW_STOP;
	
	if(Stream->next_frame)
	{
		Handle->lStreamBuffer = (char*)&Handle->StreamBuffer[Handle->lStreamBuffer] - (char*)Stream->next_frame;
		memmove(Handle->StreamBuffer, Stream->next_frame, Handle->lStreamBuffer);
		//LOG_DEBUG("cached %d bytes\n", lStreamBuffer);
	}
	else
	{
		Handle->lStreamBuffer = 0;
	}
	
	if(Handle->lStreamBuffer < MP3_STREAM_BUFFER_SIZE)
	{
		do
		{
			szRead = fread(Handle->StreamBuffer + Handle->lStreamBuffer, 1, MP3_STREAM_BUFFER_SIZE - Handle->lStreamBuffer, Handle->File);
			//LOG_DEBUG("read %d bytes\n", szRead);
		}while(szRead == -1 && errno == EINTR);
		
		if(szRead == -1)
		{
			//error("input", ":read");
			return MAD_FLOW_BREAK;
		}
		else if(szRead == 0)
		{
			//input->eof = 1;
			// fixme: rewrite this
			while(szRead < MAD_BUFFER_GUARD)
				Handle->StreamBuffer[Handle->lStreamBuffer + szRead++] = 0;
		}
		
		Handle->lStreamBuffer += szRead;
	}
	
	mad_stream_buffer(Stream, Handle->StreamBuffer, Handle->lStreamBuffer);
	
	return MAD_FLOW_CONTINUE;
}

#define BUFFER_OUT_SAMPLES	2048	// MAD_Output_Callback() will generally be call to handle 1152 samples

static enum mad_flow MAD_Output_Callback(void *Data, struct mad_header const *Header, struct mad_pcm *PCM)
{
	int i, nChannels, nSamples, SampleRate;
	mad_fixed_t const *SamplesLeft, *SamplesRight;
	mad_fixed_t Sample;
	int BufferOut[BUFFER_OUT_SAMPLES];
	TMP3Handle *Handle = (TMP3Handle*)Data;

#if 0
	static struct timeval tv_last = {0,0};
	struct timeval tv_now;
	gettimeofday(&tv_now, NULL);
	printf( "MP3 time to process frame: %d.%06d\n", tv_now.tv_sec - tv_last.tv_sec + ((tv_now.tv_usec - tv_last.tv_usec < 0) ? -1 : 0), (tv_now.tv_usec - tv_last.tv_usec < 0) ? (tv_now.tv_usec - tv_last.tv_usec + 1000000) : (tv_now.tv_usec - tv_last.tv_usec));
	tv_last.tv_sec = tv_now.tv_sec;
	tv_last.tv_usec = tv_now.tv_usec;
	LOG_DEBUG("MP3 frame duration: %f \n", Header->duration.seconds+ (double) Header->duration.fraction*1.0/MAD_TIMER_RESOLUTION);
#endif
	
	nChannels = PCM->channels;
	nSamples = PCM->length;
	SamplesLeft = PCM->samples[0];
	SamplesRight = PCM->samples[1];
	SampleRate = PCM->samplerate;
	
	if(Handle->FirstFrame)
	{
		Handle->FirstFrame = 0;
		LOG_DEBUG("mp3 stream info: nChannels=%d, nSamples=%d, SampleRate=%d\n", nChannels, nSamples, SampleRate);
		
		if(nChannels != 1 && nChannels != 2)
		{
			LOG_DEBUG("error: invalid channel number\n");
			return MAD_FLOW_BREAK;
		}
		
		if(Handle->TargetSampleRate != SampleRate && !Handle->ResampleInitOK)
		{
			// init left resample data
			if(!Resample_Init(&Handle->ResampleLeftCtx, SampleRate, Handle->TargetSampleRate))
			{
				LOG_DEBUG("error: Resample_Init()\n");
				return MAD_FLOW_BREAK;
			}
			Handle->ResampleLeft = malloc(Handle->TargetSampleRate * sizeof(mad_fixed_t));
			
			// init right resample data, if needed
			if(nChannels == 2)
			{
				if(!Resample_Init(&Handle->ResampleRightCtx, SampleRate, Handle->TargetSampleRate))
				{
					LOG_DEBUG("error: Resample_Init()\n");
					return MAD_FLOW_BREAK;
				}
				Handle->ResampleRight = malloc(Handle->TargetSampleRate * sizeof(mad_fixed_t));
			}
			
			Handle->ResampleInitOK = 1;
		}
	}
	
	
	// do resampling before stereo => mono, we should do this process once...
	if(Handle->ResampleInitOK)
	{
		nSamples = Resample_Block(&Handle->ResampleLeftCtx, PCM->length, SamplesLeft, Handle->ResampleLeft);
    	SamplesLeft = Handle->ResampleLeft;
    	
		if(nChannels == 2)
		{
			Resample_Block(&Handle->ResampleRightCtx, PCM->length, SamplesRight, Handle->ResampleRight);
			SamplesRight = Handle->ResampleRight;
		}
	}
	
	switch(nChannels)
	{
		case 2:
		{
			i = 0;
			while(nSamples--)
			{
				// mix channels
				// fixme: use mad_f_div and mad_f_add to do clean calculation
				Sample = *SamplesLeft++;
				Sample += *SamplesRight++;
				Sample /= 2;
				
				BufferOut[i++] = scale(Sample);
				if(i >= BUFFER_OUT_SAMPLES)
				{
					if(!Handle->WriteCallback(BufferOut, i, Handle->Parameter))
						return MAD_FLOW_STOP;
					i = 0;
				}
			}
			if(!Handle->WriteCallback(BufferOut, i, Handle->Parameter))
				return MAD_FLOW_STOP;
			break;
		}
		
		case 1:
		{
			i = 0;
			while(nSamples--)
			{
				Sample = *SamplesLeft++;
				
				BufferOut[i++] = scale(Sample);
				if(i >= BUFFER_OUT_SAMPLES)
				{
					if(!Handle->WriteCallback(BufferOut, i, Handle->Parameter))
						return MAD_FLOW_STOP;
					i = 0;
				}
			}
			if(!Handle->WriteCallback(BufferOut, i, Handle->Parameter))
				return MAD_FLOW_STOP;
			break;
		}
	}
	
	return MAD_FLOW_CONTINUE;
}


int MP3_DecodeThread(void *hThread, void *Data)
{
	TMP3Handle *Handle = (TMP3Handle*)Data;
	int Result;
	
	
	TRACE();
	
	mad_decoder_init(&Handle->Decoder, Handle, MAD_Input_Callback, 0, 0, MAD_Output_Callback, MAD_Error_Callback, 0);
	
	Result = mad_decoder_run(&Handle->Decoder, MAD_DECODER_MODE_SYNC);
	
	mad_decoder_finish(&Handle->Decoder);
	
	if(Handle->ResampleLeft)
	{
		free(Handle->ResampleLeft);
		Handle->ResampleLeft = NULL;
	}
	
	if(Handle->ResampleRight)
	{
		free(Handle->ResampleRight);
		Handle->ResampleRight = NULL;
	}
	
	fclose(Handle->File);
	Handle->File = NULL;
	
	// use close callback to signal application to free data with MP3_Close()
	if(Handle->CloseCallback)
		Handle->CloseCallback(Handle->Parameter);
	
	return 0;
}


TMP3Handle * MP3_Open(char *Filename, int SampleRate, MP3WriteCallback WriteCallback, MP3CloseCallback CloseCallback, void *Parameter)
{
	TMP3Handle *Handle = NULL;
	FILE *File;
	
	
	TRACE();
	
	File = fopen(Filename, "rb");
	if(!File)
	{
		LOG_DEBUG("error: opening '%s'\n", Filename);
		return NULL;
	}
	
	Handle = malloc(sizeof(TMP3Handle));
	memset(Handle, 0, sizeof(TMP3Handle));
	
	Handle->TargetSampleRate = SampleRate;
	Handle->File = File;
	Handle->WriteCallback = WriteCallback;
	Handle->CloseCallback = CloseCallback;
	Handle->Parameter = Parameter;
	Handle->FirstFrame = 1;
	
	Handle->hThread = Thread_Master_Open(MP3_DecodeThread, (void*)Handle);
	
	return Handle;
}


void MP3_Close(TMP3Handle *Handle)
{
	TRACE();
	
	if(Handle)
	{
		Thread_Master_SetCloseEvent(Handle->hThread);
		Thread_Master_WaitThreadTermination(Handle->hThread, 10, 1);
		Thread_Master_Close(Handle->hThread);
		
		if(Handle->File)
			fclose(Handle->File);
		
		if(Handle->ResampleLeft)
			free(Handle->ResampleLeft);
		
		if(Handle->ResampleRight)
			free(Handle->ResampleRight);
		
		free(Handle);
	}
}
