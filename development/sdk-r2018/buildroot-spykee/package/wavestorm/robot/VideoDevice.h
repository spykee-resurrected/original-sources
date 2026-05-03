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

#ifndef _INC_VIDEO_DEVICE_
#define _INC_VIDEO_DEVICE_

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/videodev.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include <Types.h>

typedef struct
{
	int hDevice;
//	int i; // temporary counter
	struct video_capability Capability;
	struct video_channel Channel;
	struct video_window Window;
	struct video_picture Properties;
	struct video_mbuf MemoryBuffer;
	struct video_mmap* MemoryMaps;
	char* MemoryMap;
	int Width;
	int Height;
	int Depth;
	int Palette;
	int BufferIndex;
	int ImageSize;
	int Mode;
}TVideoDevice;

#define IMAGE_MODE_RGB24	0
#define IMAGE_MODE_JPEG		1


int				Video_GetJPEGSize(unsigned char *Buffer, int szBuffer);

void			Video_Close(TVideoDevice *VideoDevice);
TVideoDevice *	Video_Init(char *Device, int Mode);
BYTE *			Video_NextFrame(TVideoDevice *VideoDevice);
int				Video_UpdateParameters(TVideoDevice *VideoDevice, int Brightness, int Hue, int Color, int Contrast, int Whiteness);

#endif
