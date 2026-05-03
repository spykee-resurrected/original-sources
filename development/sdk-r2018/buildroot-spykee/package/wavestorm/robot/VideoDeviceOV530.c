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
#include <semaphore.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/select.h>
#include <sys/time.h>
#include <errno.h>
#include <sys/soundcard.h>
#include <time.h>
#include <sys/mman.h>
#include <libgen.h>

#include <VideoDeviceOV530.h>
#include <Log.h>
#include <Types.h>

#include "log-syslog.h"
#include "misc.h"

#define USE_MMAP

#define Set_Bright      _IOW('u',100,int)
#define Set_Jpegrate    _IOW('u',101,int)
#define Set_Contrast    _IOW('u',102,int)
#define Set_Saturation  _IOW('u',103,int)

#define Set_VGA         _IOW('u',104,int)
#define Set_QVGA        _IOW('u',105,int)
//#define Set_QQVGA       _IOW('u',106,int)
#define Set_QQVGA		_IOW('u',111,int)


#define IMAGE_WIDTH		320
#define IMAGE_HEIGHT	240
#define IMAGE_SIZE		(IMAGE_WIDTH * IMAGE_HEIGHT * 3)

void VideoDeviceOV530_Close(void *Handle)
{
	TVideoDeviceOV530 *VideoDevice = (TVideoDeviceOV530*)Handle;
	
	
	if(VideoDevice)
	{
		if(VideoDevice->vmbuffer)
		{
			//VideoDevice->video_buf = NULL;
			munmap(VideoDevice->vmbuffer, VideoDevice->vmbuf.size);
			VideoDevice->vmbuffer = NULL;
		}
		
		close(VideoDevice->FD);
		
		free(VideoDevice);
	}
}


void * VideoDeviceOV530_OpenEx(char *Device, int UseQQVGA)
{
	TVideoDeviceOV530 *VideoDevice = NULL;
	int k;
		
	VideoDevice = malloc(sizeof(TVideoDeviceOV530));
	memset(VideoDevice, 0, sizeof(TVideoDeviceOV530));
	
	VideoDevice->FD = open(Device, O_RDWR);
	if(VideoDevice->FD == -1)
	{
		log_perror(LOG_ERR, "error: opening device '%s'\n", Device);
		VideoDeviceOV530_Close(VideoDevice);
		return NULL;
	}
	set_cloexec_flag(VideoDevice->FD, 1);
	
	// set to QVGA
	if(!UseQQVGA)
	{
		printf("using QVGA format\n");
		k = 1;
		if(ioctl(VideoDevice->FD, Set_QVGA, &k) == -1)
		{
			log_perror(LOG_ERR, "error: ioctl(Set_QVGA)\n");
			VideoDeviceOV530_Close(VideoDevice);
			return NULL;
		}
	}
	else
	{
		printf("using QQVGA format\n");
		k = 1;
		if(ioctl(VideoDevice->FD, Set_QQVGA, &k) == -1)
		{
			log_perror(LOG_ERR, "error: ioctl(Set_QQVGA)\n");
			VideoDeviceOV530_Close(VideoDevice);
			return NULL;
		}
	}
	
	ioctl(VideoDevice->FD, VIDIOCGMBUF, &VideoDevice->vmbuf);
	printf("video: size=%d, frames=%d, offset[0]=%d, offset[1]=%d\n", VideoDevice->vmbuf.size, VideoDevice->vmbuf.frames, VideoDevice->vmbuf.offsets[0], VideoDevice->vmbuf.offsets[1]);
	//	video: size=1843216, frames=2, offset[0]=0, offset[1]=921608
	
	VideoDevice->vmbuffer = mmap(0, VideoDevice->vmbuf.size, PROT_READ, MAP_SHARED, VideoDevice->FD, 0);
	if(!VideoDevice->vmbuffer)
	{
		log_perror(LOG_ERR, "error: mmap()\n");
		VideoDeviceOV530_Close(VideoDevice);
		return NULL;
	}
	
	VideoDevice->vmmap.format = VIDEO_PALETTE_YUV420;
	VideoDevice->vmmap.frame = 1;
	VideoDevice->vmmap.width = IMAGE_WIDTH;
	VideoDevice->vmmap.height = IMAGE_HEIGHT;
	if(!UseQQVGA)
	{
		VideoDevice->vmmap.width /= 2;
		VideoDevice->vmmap.height /= 2;
	}

	return (void*)VideoDevice;
}


int VideoDeviceOV530_GetFrame(void *Handle, BYTE *pFrame, int *pszFrame)
{
	TVideoDeviceOV530 *VideoDevice = (TVideoDeviceOV530*)Handle;
	int i;
	unsigned short *vmpointer = NULL;
	char *video_buf;
	int szFrame;
	BYTE *Ptr;
	
	
	if(!VideoDevice || !pFrame || !pszFrame)
		return 0;
	 
	VideoDevice->vmmap.frame = (VideoDevice->vmmap.frame + 1) % VideoDevice->vmbuf.frames;
	
	if(ioctl(VideoDevice->FD, VIDIOCMCAPTURE, &VideoDevice->vmmap) == -1)
	{
		log_perror(LOG_ERR, "error: ioctl(VIDIOCMCAPTURE)\n");
		return 0;
	} 
	
	if(ioctl(VideoDevice->FD, VIDIOCSYNC, &VideoDevice->vmmap.frame) == -1)
	{
		log_perror(LOG_ERR, "error: ioctl(VIDIOCSYNC)\n");
		return 0;
	}
	
	
	// The length / 8 of the JPEG is stored in the first 2 bytes of vmbuffer
	// in fact, it is the upper limit
	vmpointer = (unsigned short*)(VideoDevice->vmbuffer + VideoDevice->vmbuf.offsets[VideoDevice->vmmap.frame]);
	szFrame = (int)((unsigned int)(vmpointer[0]) << 3);
	video_buf = VideoDevice->vmbuffer + VideoDevice->vmbuf.offsets[VideoDevice->vmmap.frame];
	
	// LOG_DEBUG("vmpointer[0]=%x,vmpointer[1]=%x,vmpointer[2]=%x,vmpointer[3]=%x\n", vmpointer[0], vmpointer[1], vmpointer[2], vmpointer[3]);
	
	if(vmpointer[0] == 0x5453 && vmpointer[1] == 0x504f)
	{
		//driver send me "STOP" message
		log_msg(LOG_ERR, "error: driver sent stop...\n");
		return 0;
	}
	
	if(szFrame <= 0)
	{
		log_msg(LOG_ERR, "error: reading video device, size too short\n");
		*pszFrame = 0;
		return 1;
	}
	
	/* skip "size" in first 2 bytes */
	Ptr = video_buf + 2;

	/* find the end of the jpeg file, skip 0x0 and look for 0xFFD9 */
	for (i = szFrame; Ptr[i] == 0 && i != 0; i--);
	for (; (Ptr[i-1] != 0xff || Ptr[i] != 0xd9) && i != 0 ; i--);
	if (i == 0) {
		log_msg(LOG_ERR, "no eof in jpeg image");
		*pszFrame = 0;
		return 1;
	}
	
	szFrame = i+1;
		
	// ok
	memcpy(pFrame, Ptr, szFrame);
	*pszFrame = szFrame;
	
	return 1;
}
