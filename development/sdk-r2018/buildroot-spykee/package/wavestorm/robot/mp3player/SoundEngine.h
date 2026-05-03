#ifndef _INC_SOUND_ENGINE_H_
#define _INC_SOUND_ENGINE_H_

int		SoundEngine_Open(char *Device, int SampleRate, int MaxSoftwareChannels);
void	SoundEngine_Close();

/* read 16 bits raw sound file */
void *	SoundEngine_Sound_OpenRawFile(char *Filename);
void *	SoundEngine_Sound_OpenRawMemory(int *Buffer, int nsBuffer);
void	SoundEngine_Sound_Close(void *Handle);
void	SoundEngine_Sound_Play(void *Handle);

/* process stream playing */
void *	SoundEngine_Stream_Open(int nsBuffer);
void	SoundEngine_Stream_Close(void *Handle);
int		SoundEngine_Stream_Write(void *Handle, int *Buffer, int nsBuffer, int Overlapp);

#endif
