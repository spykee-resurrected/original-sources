#ifndef _INC_MP3_H_
#define _INC_MP3_H_

typedef int (*TMP3WriteCallback)(int *Buffer, int nsBuffer, void *Parameter);
typedef void (*TMP3CloseCallback)(void *Parameter);
typedef int (*TMP3ReadCallback)(uint8 *Buffer, int szBuffer, void *Parameter);
typedef int (*TMP3EOSCallback)(void *Parameter);

void *	MP3_Open(int SampleRate, TMP3WriteCallback WriteCallback, TMP3CloseCallback CloseCallback, TMP3ReadCallback ReadCallback, TMP3EOSCallback EOSCallback, void *Parameter);
void	MP3_Close(void *Handle);

#endif
