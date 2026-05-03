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

#ifndef _INC_VIDEO_DEVICE_OV530_
#define _INC_VIDEO_DEVICE_OV530_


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
	int					FD;
	struct video_mbuf	vmbuf;
	struct video_mmap	vmmap;
	char *				vmbuffer;
} TVideoDeviceOV530;

void	VideoDeviceOV530_Close(void *Handle);

void *	VideoDeviceOV530_OpenEx(char *Device, int UseQQVGA);
#define VideoDeviceOV530_Open(Device)	VideoDeviceOV530_OpenEx(Device, 0)

/* pszFrame can be 0 => do not handle the result */
int		VideoDeviceOV530_GetFrame(void *Handle, BYTE *pFrame, int *pszFrame);

#endif
