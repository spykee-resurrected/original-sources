#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <pthread.h>

#include <Audio.h>
#include <Threads.h>
#undef LOG_DEBUG
#include <Log.h>
#include <TimeTools.h>


#define AUDIO_BITS_PER_SAMPLES		16

#define FOURCC(a, b, c, d) ( ((uint32)d) | ( ((uint32)c) << 8 )  | ( ((uint32)b) << 16 ) | ( ((uint32)a) << 24 ) )

#define HANDLE_TYPE_NONE	0
#define HANDLE_TYPE_SOUND	FOURCC('s','n','d','_')
#define HANDLE_TYPE_STREAM	FOURCC('s','t','r','m')

#define LOCK(u)		EnterCriticalSection(u)
#define UNLOCK(u)	LeaveCriticalSection(u)

typedef struct
{
	uint32	Type;
	
	int *	SoundBuffer;
	int		nsSoundBuffer;	// number of samples in soundbuffer, = sizeof(SoundBuffer) / sizeof(int)
	int		nsFilled;		// for stream type only, the number of samples filled in buffer
	
}TSE_Handle;

typedef struct
{
	TSE_Handle *Handle;
	
	int nsReadPos;		// unit: sample number
	//int nSamplesRead;
	
}TSE_Channel;

static TSE_Channel *Channels = NULL;
static int nChannels = 0;
static int nUsedChannels = 0;
static CRITICAL_SECTION CS;
static int iLoop = 0;
static TAudioDevice *AudioOut = NULL;
static int *SoundBuffer = NULL;
static int nsSoundBuffer = 0;

//FILE *Debug = NULL;


TSE_Handle * SoundEngine_Stream_Open(int nsBuffer)
{
	TSE_Handle *Handle = NULL;
	int i;
	
	
	LOG_TRACE();
	
	if(nsBuffer < nsSoundBuffer)
	{
		LOG_DEBUG("error: not enough samples for stream type, should be at least %d samples\n", nsSoundBuffer);
		return NULL;
	}
	
	LOCK(&CS);
	
	if(nUsedChannels < nChannels)
	{
		TSE_Channel *pChannel;
		
		Handle = malloc(sizeof(TSE_Handle));
		memset(Handle, 0, sizeof(TSE_Handle));
		
		Handle->Type = HANDLE_TYPE_STREAM;
		Handle->nsSoundBuffer = nsBuffer;
		Handle->SoundBuffer = malloc(nsBuffer * sizeof(int));
		memset(Handle->SoundBuffer, 0, nsBuffer * sizeof(int));
		
		LOG_DEBUG("opened stream of %d samples (tick %u)\n", Handle->nsSoundBuffer, Time_GetTick());
		
		for(i=0;i<nChannels;i++)
		{
			pChannel = &Channels[i];
			
			if(!pChannel->Handle)
			{
				pChannel->Handle = Handle;
				pChannel->nsReadPos = 0;
				nUsedChannels++;
				LOG_DEBUG("playing stream on channel %d/%d (tick %u)\n", i + 1, nChannels, Time_GetTick());
				break;
			}
		}
	}
	else
	{
		LOG_DEBUG("maximum channel reached (used %d on %d)\n", nUsedChannels, nChannels);
	}
	
	UNLOCK(&CS);
	
	return Handle;
}


void SoundEngine_Stream_Close(TSE_Handle *Handle)
{
	LOG_TRACE();
	
	if(Handle)
	{
		TSE_Channel *pChannel;
		int i;
		
		LOCK(&CS);
		if(nUsedChannels > 0)
		{
			for(i=0;i<nChannels;i++)
			{
				pChannel = &Channels[i];
				
				if(pChannel->Handle == Handle)
				{
					pChannel->Handle = NULL;
					nUsedChannels--;
				}
			}
		}
		UNLOCK(&CS);
		
		if(Handle->SoundBuffer)
			free(Handle->SoundBuffer);
		free(Handle);
	}
}


int SoundEngine_Stream_Write(TSE_Handle *Handle, int *Buffer, int nsBuffer, int Overlapp)
{
	int Result = 1;
	
	
	//LOG_TRACE();
	
	// todo: use stream critical section instead
	
	LOCK(&CS);
	
	if(Handle->nsFilled + nsBuffer > Handle->nsSoundBuffer)
	{
		int k, nsOverlapp;
		int *pOverlapp, *pOverlappEnd, *pBuffer;
		
		LOG_DEBUG("warning: too many samples: filled %d/%d samples, received %d\n", Handle->nsFilled, Handle->nsSoundBuffer, nsBuffer);
		
		// fixme: segfault when nsBuffer > Handle->nsSoundBuffer
		
		if(!Overlapp)
		{
			Result = 0;
			goto _end_;
		}
		
		// overlapp the buffers, using cross fading
		nsOverlapp = Handle->nsFilled + nsBuffer - Handle->nsSoundBuffer;
		
		pOverlappEnd = &Handle->SoundBuffer[Handle->nsFilled];
		pOverlapp = &Handle->SoundBuffer[Handle->nsFilled - nsOverlapp];
		pBuffer = Buffer;
		
		k = 0;
		while(pOverlapp < pOverlappEnd)
		{
			*pOverlapp = ((nsOverlapp - k) * (*pOverlapp)) / nsOverlapp + (k * (*pBuffer)) / nsOverlapp;
			pOverlapp++;
			pBuffer++;
			k++;
		}
		
		// then copy the tailing data
		memcpy(pOverlapp, pBuffer, (nsBuffer - nsOverlapp) * sizeof(int));
		
		Handle->nsFilled += nsBuffer - nsOverlapp;
	}
	else
	{
		// copy all data
		
		//LOG_DEBUG("writing %d samples at offset %d (buffer of %d samples)\n", nsBuffer, Handle->nsFilled, Handle->nsSoundBuffer);
		
		memcpy(Handle->SoundBuffer + Handle->nsFilled, Buffer, nsBuffer * sizeof(int));
		Handle->nsFilled += nsBuffer;
	}
	
_end_:
	UNLOCK(&CS);
	
	return Result;
}


TSE_Handle * SoundEngine_Sound_OpenRawFile(char *Filename)
{
	FILE *File;
	int i, szFile, nsFile, szRead, szToRead;
	TSE_Handle *Handle = NULL;
	short Buffer[1024];
	int *pOut;
	
	
	LOG_TRACE();
	
	File = fopen(Filename, "rb");
	if(!File)
	{
		LOG_DEBUG("error: opening file '%s'\n", Filename);
		return NULL;
	}
	
	fseek(File, 0, SEEK_END);
	szFile = ftell(File);
	fseek(File, 0, SEEK_SET);
	
	// number of samples in mono / 16 bits raw file
	nsFile = szFile / 2;
	
	Handle = malloc(sizeof(TSE_Handle));
	memset(Handle, 0, sizeof(TSE_Handle));
	
	Handle->SoundBuffer = malloc(nsFile * sizeof(int));
	memset(Handle->SoundBuffer, 0, nsFile * sizeof(int));
	
	szToRead = szFile;
	pOut = Handle->SoundBuffer;
	while(szToRead > 0)
	{
		if(feof(File))
			break;
		
		szRead = fread(Buffer, 1, sizeof(Buffer), File);
		
		for(i=0;i<szRead/sizeof(short);i++)
		{
			*pOut++ = (int)Buffer[i];
		}
		
		szToRead -= szRead;
	}
	fclose(File);
	
	Handle->nsSoundBuffer = ((char*)pOut - (char*)Handle->SoundBuffer) / sizeof(int);
	Handle->Type = HANDLE_TYPE_SOUND;
	
	LOG_DEBUG("opened raw sound form file of %d bytes, read %d samples (tick %u)\n", szFile, Handle->nsSoundBuffer, Time_GetTick());
	
	return Handle;
}


void * SoundEngine_Sound_OpenRawMemory(int *Buffer, int nsBuffer)
{
	TSE_Handle *Handle = NULL;
	
	
	LOG_TRACE();
	
	Handle = malloc(sizeof(TSE_Handle));
	memset(Handle, 0, sizeof(TSE_Handle));
	
	Handle->SoundBuffer = malloc(nsBuffer * sizeof(int));
	memset(Handle->SoundBuffer, 0, nsBuffer * sizeof(int));
	memcpy(Handle->SoundBuffer, Buffer, nsBuffer * sizeof(int));
	Handle->nsSoundBuffer = nsBuffer;
	Handle->Type = HANDLE_TYPE_SOUND;
	
	LOG_DEBUG("opened raw sound from memory, read %d samples (tick %u)\n", nsBuffer, Time_GetTick());
	
	return Handle;
}


void SoundEngine_Sound_Close(TSE_Handle *Handle)
{
	LOG_TRACE();
	
	if(Handle)
	{
		TSE_Channel *pChannel;
		int i;
		
		LOCK(&CS);
		if(nUsedChannels > 0)
		{
			for(i=0;i<nChannels;i++)
			{
				pChannel = &Channels[i];
				
				if(pChannel->Handle == Handle)
				{
					pChannel->Handle = NULL;
					nUsedChannels--;
				}
			}
		}
		UNLOCK(&CS);
		
		if(Handle->SoundBuffer)
			free(Handle->SoundBuffer);
		free(Handle);
	}
}


void SoundEngine_Sound_Play(TSE_Handle *Handle)
{
	TSE_Channel *pChannel;
	int i;
	
	LOG_TRACE();
	
	LOCK(&CS);
	
	if(nUsedChannels < nChannels)
	{
		for(i=0;i<nChannels;i++)
		{
			pChannel = &Channels[i];
			
			if(!pChannel->Handle)
			{
				pChannel->Handle = Handle;
				pChannel->nsReadPos = 0;
				nUsedChannels++;
				LOG_DEBUG("playing sound on channel %d/%d (tick %u)\n", i + 1, nChannels, Time_GetTick());
				break;
			}
		}
	}
	else
	{
		LOG_DEBUG("maximum channel reached\n");
	}
	
	UNLOCK(&CS);
}


static int AudioOutCallback(uint8 *Buffer, int szBuffer, int BitsPerSamples)
{
	TSE_Channel *pChannel;
	TSE_Handle *pHandle;
	int i, nsCopy, StopChannel, Sample;
	short *pOut;
	int *pIn, *pMix, *pInEnd;
	
	
	//LOG_DEBUG("entering in callback loop nr %d (tick %u)\n", iLoop++, Time_GetTick());
	LOG_DEBUG("AudioOutCallback(%d)\n", szBuffer);
	
	// reset audio buffer
	memset(Buffer, 0, szBuffer);
	memset(SoundBuffer, 0, nsSoundBuffer * sizeof(int));
	
	// assert number of samples requested
	/*
	if((szBuffer * 8) / AUDIO_BITS_PER_SAMPLES != nsSoundBuffer)
	{
		LOG_DEBUG("critical error: audio buffer size changed !\n");
		exit(0);
	}
	*/
	
	// mix channels
	LOCK(&CS);
	for(i=0;i<nChannels;i++)
	{
		pChannel = &Channels[i];
		pHandle = pChannel->Handle;
		
		if(!pHandle)
			continue;
		
		switch(pHandle->Type)
		{
			case HANDLE_TYPE_SOUND:
			{
				pMix = SoundBuffer;
				pIn = pHandle->SoundBuffer + pChannel->nsReadPos;
				
				nsCopy = nsSoundBuffer;
				StopChannel = 0;
				if(pChannel->nsReadPos + nsSoundBuffer > pHandle->nsSoundBuffer)
				{
					nsCopy = pHandle->nsSoundBuffer - pChannel->nsReadPos;
					StopChannel = 1;
				}
				
				pInEnd = pIn + nsCopy;
				
				//LOG_DEBUG("playing %d samples of sound channel %d/%d at offset %d\n", nsCopy, i + 1, nChannels, pChannel->nsReadPos);
				
				// copy data
				while(pIn < pInEnd)
				{
					*pMix++ += *pIn++;
				}
				
				pChannel->nsReadPos += nsCopy;
				
				// stop channel if needed
				if(StopChannel)
				{
					LOG_DEBUG("stopping sound on channel %d/%d\n", i + 1, nChannels);
					pChannel->nsReadPos = 0;
					pChannel->Handle = NULL;
					nUsedChannels--;
				}
				break;
			}
			
			case HANDLE_TYPE_STREAM:
			{
				int Flushed = 0;
				
				pMix = SoundBuffer;
				pIn = pHandle->SoundBuffer;
				
				//LOG_DEBUG("playing samples of stream channel %d/%d\n", i + 1, nChannels);
				
				nsCopy = nsSoundBuffer;
				if(pHandle->nsFilled < nsSoundBuffer)
				{
					LOG_DEBUG("warning: not enough samples (%d/%d)\n", pHandle->nsFilled, nsSoundBuffer);
					nsCopy = pHandle->nsFilled;
					Flushed = 1;
				}
				
				pInEnd = pIn + nsCopy;
				
				//LOG_DEBUG("playing %d samples of stream channel %d/%d at offset %d\n", nsCopy, i + 1, nChannels, pChannel->nsReadPos);
				
				// copy data
				while(pIn < pInEnd)
				{
					*pMix++ += *pIn++;
				}
				
				// update buffer
				if(Flushed)
				{
					pHandle->nsFilled = 0;
				}
				else
				{
					pHandle->nsFilled -= nsCopy;
					memmove(pHandle->SoundBuffer, &pHandle->SoundBuffer[nsCopy], (pHandle->nsSoundBuffer - nsCopy) * sizeof(int));
				}
				
				pChannel->nsReadPos += nsCopy;
				
				break;
			}
			
			default:
			{
				LOG_DEBUG("error: invalid handle type %08x\n", pHandle->Type);
				break;
			}
		}
	}
	UNLOCK(&CS);
	
	// copy mix buffer to audio buffer, clip if needed
	pIn = SoundBuffer;
	// fixme: this can be done once elsewhere
	pInEnd = SoundBuffer + nsSoundBuffer;
	pOut = (short*)(Buffer);
	while(pIn < pInEnd)
	{
		Sample = *pIn++;
		
		if(Sample > 32767)
			Sample = 32767;
		if(Sample < -32767)
			Sample = -32767;
		
		*pOut++ = (short)Sample;
	}
	
	//fwrite(Buffer, 1, szBuffer, Debug);
	
	return szBuffer;
}


int SoundEngine_Open(char *Device, int SampleRate, int MaxSoftwareChannels)
{
	// k = granularity factor, the higher, the better
	int k = 16, szBuffer;
	
	
	LOG_TRACE();
	
	//Debug = fopen("soundengine.raw", "wb");
	
	InitializeCriticalSection(&CS);
	
	nChannels = MaxSoftwareChannels;
	Channels = malloc(nChannels * sizeof(TSE_Channel));
	memset(Channels, 0, nChannels * sizeof(TSE_Channel));
	
	iLoop = 0;
	
	// number of samples for mixer buffer
	nsSoundBuffer = SampleRate / k;
	SoundBuffer = malloc(nsSoundBuffer * sizeof(int));
	
	// size of audio buffer
	szBuffer = (nsSoundBuffer * AUDIO_BITS_PER_SAMPLES) / 8;
	
	LOG_DEBUG("opening sound engine, nr samples is %d, nr max channels is %d, at sample rate %d\n", nsSoundBuffer, nChannels, SampleRate);
	
	AudioOut = Audio_Out_Open(Device, SampleRate, AUDIO_BITS_PER_SAMPLES, szBuffer, AudioOutCallback);
	
	return 1;
}


void SoundEngine_Close(void)
{
	int i;
	
	
	LOG_TRACE();
	
	if(!AudioOut)
		return;
	
	// close audio out, so no more callback function are called
	Audio_Out_Close(AudioOut);
	AudioOut = NULL;
	
	// destroy channels
	if(Channels)
	{
		TSE_Channel *pChannel;
		
		for(i=0;i<nChannels;i++)
		{
			pChannel = &Channels[i];
			
			if(pChannel->Handle)
			{
				TSE_Handle *Handle = pChannel->Handle;
				if(Handle->SoundBuffer)
					free(Handle->SoundBuffer);
				
				free(Handle);
			}
		}
		free(Channels);
		Channels = NULL;
	}
	
	if(SoundBuffer)
		free(SoundBuffer);
	SoundBuffer = NULL;
	nsSoundBuffer = 0;
	
	DeleteCriticalSection(&CS);
	
	//if(Debug)
	//	fclose(Debug);
}
