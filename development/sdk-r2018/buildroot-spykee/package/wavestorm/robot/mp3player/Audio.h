#ifndef _INC_AUDIO_H_
#define _INC_AUDIO_H_

#include <Types.h>


//#include <speex/speex.h>
//#include <speex/speex_preprocess.h>

typedef int (*ProcessAudioSamples)(uint8 *Buffer, int szBuffer, int BitsPerSamples);

typedef struct
{
	int FD;
	int szBuffer;
	
	int SampleRate;
	int BitsPerSamples;
	int Stereo;
	
	ProcessAudioSamples Callback;
	
	void *hThread;	// thread handle
	
//	SpeexPreprocessState *preprocess_state; /* for denoise micro */
	
}TAudioDevice;


void			Audio_Out_Close(TAudioDevice *Device);
TAudioDevice *	Audio_Out_Open(char *Device, int SampleRate, int BitsPerSamples, int szBuffer, ProcessAudioSamples Callback);

void			Audio_In_Close(TAudioDevice *Device);
TAudioDevice *	Audio_In_Open(char *Device, int SampleRate, int BitsPerSamples, int szBuffer, ProcessAudioSamples Callback, int denoise);

#endif
