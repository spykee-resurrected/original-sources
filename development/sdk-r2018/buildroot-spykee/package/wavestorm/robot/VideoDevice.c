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

#include <VideoDevice.h>
#include <Log.h>
#include <Robot.h>

#include "misc.h"

#define DEVICE_CHANNEL	0
#define VIDEO_PALETTE_RAW_JPEG  20
#define VIDEO_PALETTE_JPEG 21


int Video_GetJPEGSize(unsigned char *Buffer, int szBuffer)
{
	int i;
	
	for(i=1024;i<szBuffer;i++)
	{
		if((Buffer[i] == 0xFF) && (Buffer[i+1] == 0xD9))
			return i+10;
	}
	return -1;
}

BYTE * Video_NextFrame(TVideoDevice *VideoDevice)
{
	int hDevice, BufferIndex;
	struct video_mmap* MemoryMaps;
	
	
	hDevice = VideoDevice->hDevice;
	MemoryMaps = VideoDevice->MemoryMaps;
	BufferIndex = VideoDevice->BufferIndex;
	
	// send a request to begin capturing to the currently indexed buffer
	if(ioctl(hDevice, VIDIOCMCAPTURE, &MemoryMaps[BufferIndex]) == -1)
	{
		// capture request failed
		LOG_DEBUG("error: ioctl(VIDIOCMCAPTURE)\n");
		//return NULL;
	}
	
	// move BufferIndex to the next frame
	BufferIndex = (BufferIndex + 1) % VideoDevice->MemoryBuffer.frames;
	
	// wait for the currently indexed frame to complete capture
	if(ioctl(hDevice, VIDIOCSYNC, &MemoryMaps[BufferIndex]) == -1)
	{
		// sync request failed
		LOG_DEBUG("error: ioctl(VIDIOCSYNC)\n");
	}
	
	VideoDevice->BufferIndex = BufferIndex;
	
	// return the address of the frame data for the current buffer index
	return (BYTE*)(VideoDevice->MemoryMap + VideoDevice->MemoryBuffer.offsets[BufferIndex]);
}


int Video_UpdateParameters(TVideoDevice *VideoDevice, int Brightness, int Hue, int Color, int Contrast, int Whiteness)
{
	VideoDevice->Properties.brightness = 600 * Brightness;
	VideoDevice->Properties.hue = 600 * Hue;
	VideoDevice->Properties.colour = 600 * Color;
	VideoDevice->Properties.contrast = 600 * Contrast;
	VideoDevice->Properties.whiteness = 600 * Whiteness;
	
	LOG_DEBUG("VIDIOCSPICT(%d,%d,%d,%d,%d)\n", VideoDevice->Properties.brightness, VideoDevice->Properties.hue, VideoDevice->Properties.colour, VideoDevice->Properties.contrast, VideoDevice->Properties.whiteness);
	
	if(ioctl(VideoDevice->hDevice, VIDIOCSPICT, &VideoDevice->Properties) < 0)
	{
		LOG_DEBUG("error: ioctl(VIDIOCSPICT)\n");
		return 0;
	}
	
	if(ioctl(VideoDevice->hDevice, VIDIOCGPICT, &VideoDevice->Properties) < 0)
	{
		LOG_DEBUG("error: ioctl(VIDIOCGPICT)\n");
		return 0;
	}
	
	LOG_DEBUG("VIDIOCGPICT(%d,%d,%d,%d,%d)\n", VideoDevice->Properties.brightness, VideoDevice->Properties.hue, VideoDevice->Properties.colour, VideoDevice->Properties.contrast, VideoDevice->Properties.whiteness);
	
	return 1;
}

TVideoDevice *Video_Init(char *Device, int Mode)
{
	TVideoDevice *VideoDevice;
	int hDevice = 0;
	struct video_capability Capability;
	struct video_channel Channel;
	struct video_window Window;
	struct video_picture Properties;
	struct video_mbuf MemoryBuffer;
	struct video_mmap* MemoryMaps;
	char * MemoryMap;
	int Width = IMG_WIDTH;
	int Height = IMG_HEIGHT;
	int Depth;
	int Palette;
	int BufferIndex;
	int i;
	
	
	// open the device
	hDevice = open(Device, O_RDWR);
	if(hDevice == -1)
	{
		// could not open device
		LOG_DEBUG("error: opening device %s: %s (%d)\n", Device, strerror(errno), errno);
		return NULL;
	}
	set_cloexec_flag(hDevice, 1);
	
	// get device capabilities
	if(ioctl(hDevice, VIDIOCGCAP, &Capability) == -1)
	{
		// query failed
		LOG_DEBUG("error: ioctl(VIDIOCGCAP)\n");
		return NULL;
	}
	
	if((Capability.type & VID_TYPE_CAPTURE) == 0)
	{
		// this device cannot capture video to memory, exit
		LOG_DEBUG("error: this device cannot capture video to memory\n");
		return NULL;
	}
	
	LOG_DEBUG("video capability\n");
	LOG_DEBUG("  name:       %s\n", Capability.name);
	LOG_DEBUG("  type:       %d\n", Capability.type);
	LOG_DEBUG("  channels:   %d\n", Capability.channels);
	LOG_DEBUG("  audios:     %d\n", Capability.audios);
	LOG_DEBUG("  maxwidth:   %d\n", Capability.maxwidth);
	LOG_DEBUG("  maxheight:  %d\n", Capability.maxheight);
	LOG_DEBUG("  minwidth:   %d\n", Capability.minwidth);
	LOG_DEBUG("  minheight:  %d\n", Capability.minheight);
	
	Channel.channel = DEVICE_CHANNEL;
	if(ioctl(hDevice, VIDIOCGCHAN, &Channel) == -1)
	{
		// ioctl success, Channel contains information about this channel
		LOG_DEBUG("error: could not use channel %d\n", DEVICE_CHANNEL);
		return NULL;
	}
	LOG_DEBUG("using channel %d (%s)\n", Channel.channel, Channel.name);
	
	// set the selected channel
	Channel.channel = DEVICE_CHANNEL;
	Channel.norm = VIDEO_MODE_NTSC;
	if(ioctl(hDevice, VIDIOCSCHAN, &Channel) == -1)
	{
		// could not set the selected channel
		LOG_DEBUG("error: could not set channel #%d\n", DEVICE_CHANNEL);
	}
	
	// retrieve the actual width and height of the capturing images
	if(ioctl(hDevice, VIDIOCGWIN, &Window) == -1)
	{
		LOG_DEBUG("error: ioctl(VIDIOCGWIN)\n");
		return NULL;
	}
	
	LOG_DEBUG("video window\n");
	LOG_DEBUG("  x:          %d\n", Window.x);
	LOG_DEBUG("  y:          %d\n", Window.y);
	LOG_DEBUG("  width:      %d\n", Window.width);
	LOG_DEBUG("  height:     %d\n", Window.height);
	LOG_DEBUG("  chromakey:  %d\n", Window.chromakey);
	LOG_DEBUG("  flags:      %d\n", Window.flags);
	
	Window.width = IMG_WIDTH;
	Window.height = IMG_HEIGHT;
	
	if(ioctl(hDevice, VIDIOCSWIN, &Window) == -1)
	{
		LOG_DEBUG("error: ioctl(VIDIOCSWIN)\n");
		return NULL;
	}
	
	if(ioctl(hDevice, VIDIOCGWIN, &Window) == -1)
	{
		LOG_DEBUG("error: ioctl(VIDIOCGWIN)\n");
		return NULL;
	}
	
	LOG_DEBUG("video window\n");
	LOG_DEBUG("  x:          %d\n", Window.x);
	LOG_DEBUG("  y:          %d\n", Window.y);
	LOG_DEBUG("  width:      %d\n", Window.width);
	LOG_DEBUG("  height:     %d\n", Window.height);
	LOG_DEBUG("  chromakey:  %d\n", Window.chromakey);
	LOG_DEBUG("  flags:      %d\n", Window.flags);
	
	Width = Window.width;
	Height = Window.height;
	LOG_DEBUG("capturing dimensions: (%d x %d)\n", Width, Height);
	
	
	// set the desired width and height
	
	// request that we capture to 24bit RGB
	
	// get image properties
	if(ioctl(hDevice, VIDIOCGPICT, &Properties) != -1)
	{
		// successfully retrieved the default image properties
		
		// the following values are for requesting 24bit RGB
		Properties.depth = IMG_DEPTH;
		
		if(Mode == IMAGE_MODE_RGB24)
			Properties.palette = VIDEO_PALETTE_RGB24;
		else
			Properties.palette = VIDEO_PALETTE_JPEG;
		
		if(ioctl(hDevice, VIDIOCSPICT, &Properties) == -1)
		{
			// failed to set the image properties
			LOG_DEBUG("error: ioctl(VIDIOCSPICT)\n");
		}
	}
	
	/*
	LOG_DEBUG("Picture properties:\n");
	LOG_DEBUG("  brightness: %d\n", Properties.brightness);
	LOG_DEBUG("  hue:        %d\n", Properties.hue);
	LOG_DEBUG("  color:      %d\n", Properties.colour);
	LOG_DEBUG("  contrast:   %d\n", Properties.contrast);
	LOG_DEBUG("  whiteness:  %d\n", Properties.whiteness);
	
	Properties.brightness = 30000;
	Properties.hue = 30000;
	Properties.colour = 30000;
	Properties.contrast = 30000;
	Properties.whiteness = 30000;
	
	if(ioctl(hDevice, VIDIOCSPICT, &Properties) == -1)
	{
		LOG_DEBUG("error: VIDIOCSPICT\n");
	}
	*/
	
	// verify that the requested capture pixel depth and palette succeeded
	if(ioctl(hDevice, VIDIOCGPICT, &Properties) == -1)
	{
		// failed to retrieve default image properties
		LOG_DEBUG("error: failed to retrieve the video depth and palette\n");
		return NULL;
	}
	Depth = Properties.depth;
	Palette = Properties.palette;
	
	if((Depth != IMG_DEPTH))
		LOG_DEBUG("warning: image depth changed (%d/%d)\n", Depth, IMG_DEPTH);
	
	if(Mode == IMAGE_MODE_RGB24)
	{
		if(Palette != VIDEO_PALETTE_RGB24)
			LOG_DEBUG("warning: format is not 24bit RGB\n");
		else
			LOG_DEBUG("capture 24bit RGB frames\n");
	}
	else
	{
		if(Palette != VIDEO_PALETTE_JPEG)
			LOG_DEBUG("warning: format is not JPEG\n");
		else
			LOG_DEBUG("capturing JPEG frames\n");
	}
	
	LOG_DEBUG("Picture properties:\n");
	LOG_DEBUG("  brightness: %d\n", Properties.brightness);
	LOG_DEBUG("  hue:        %d\n", Properties.hue);
	LOG_DEBUG("  color:      %d\n", Properties.colour);
	LOG_DEBUG("  contrast:   %d\n", Properties.contrast);
	LOG_DEBUG("  whiteness:  %d\n", Properties.whiteness);
	LOG_DEBUG("  depth:      %d\n", Properties.depth);
	LOG_DEBUG("  palette:    %d\n", Properties.palette);
	
	// obtain memory about capture space
	if(ioctl(hDevice, VIDIOCGMBUF, &MemoryBuffer) == -1)
	{
		// failed to retrieve information about capture memory space
		LOG_DEBUG("error: failed to retrieve information about MMIO space\n");
		return NULL;
	}
	
	LOG_DEBUG("mmap info\n");
	LOG_DEBUG("  size: %d\n", MemoryBuffer.size);
	LOG_DEBUG("  frames: %d\n", MemoryBuffer.frames);
	
	
	// obtain memory mapped area
	MemoryMap = (char*)mmap(0, MemoryBuffer.size, PROT_READ, MAP_SHARED, hDevice, 0);
	if((int)MemoryMap == -1)
	{
		// failed to retrieve pointer to memory mapped area
		LOG_DEBUG("error: mmap(): %s (%d)\n", strerror(errno), errno);
		return NULL;
	}
	
	// allocate structures
	MemoryMaps = (struct video_mmap*)(malloc(MemoryBuffer.frames * sizeof(struct video_mmap)));
	
	// fill out the fields
	for(i=0;i<MemoryBuffer.frames;i++)
	{
		MemoryMaps[i].frame = i;
		MemoryMaps[i].width = Width;
		MemoryMaps[i].height = Height;
		MemoryMaps[i].format = Palette;
	}
	
	// request capture to each buffer except the last one
	for(i=0;i<(MemoryBuffer.frames-1);i++)
	{
		if(ioctl(hDevice, VIDIOCMCAPTURE, &MemoryMaps[i]) == -1)
		{
			// capture request failed
			LOG_DEBUG("error: ioctl(VIDIOCMCAPTURE)\n");
		}
	}
	
	// set our index to the last buffer
	BufferIndex = MemoryBuffer.frames - 1;
	
	VideoDevice = malloc(sizeof(TVideoDevice));
	memset(VideoDevice, 0, sizeof(TVideoDevice));
	
	VideoDevice->hDevice = hDevice;
	memcpy(&VideoDevice->Capability, &Capability, sizeof(struct video_capability));
	memcpy(&VideoDevice->Channel, &Channel, sizeof(struct video_channel));
	memcpy(&VideoDevice->Window, &Window, sizeof(struct video_window));
	memcpy(&VideoDevice->Properties, &Properties, sizeof(struct video_window));
	memcpy(&VideoDevice->MemoryBuffer, &MemoryBuffer, sizeof(struct video_mbuf));
	VideoDevice->MemoryMaps = MemoryMaps;
	VideoDevice->MemoryMap = MemoryMap;
	VideoDevice->Width = Width;
	VideoDevice->Height = Height;
	VideoDevice->Depth = Depth;
	VideoDevice->Palette = Palette;
	VideoDevice->BufferIndex = BufferIndex;
	
	if(Palette == VIDEO_PALETTE_RGB24)
		VideoDevice->Mode = IMAGE_MODE_RGB24;
	else
		VideoDevice->Mode = IMAGE_MODE_JPEG;
	
	VideoDevice->ImageSize = VideoDevice->Width * VideoDevice->Height * VideoDevice->Depth / 8;
	
	return VideoDevice;
}

void Video_Close(TVideoDevice *VideoDevice)
{
	if(VideoDevice)
	{
		// free the video_mmap structures
		if(VideoDevice->MemoryMaps)
			free(VideoDevice->MemoryMaps);
		
		// unmap the capture memory
		munmap(VideoDevice->MemoryMap, VideoDevice->MemoryBuffer.size);
		
		// close the device
		close(VideoDevice->hDevice);
		
		free(VideoDevice);
	}
}
