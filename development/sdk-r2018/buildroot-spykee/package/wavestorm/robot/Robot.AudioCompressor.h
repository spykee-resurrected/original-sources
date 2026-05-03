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

#ifndef _INC_ROBOT_AUDIO_COMPRESSOR_H_
#define _INC_ROBOT_AUDIO_COMPRESSOR_H_

#include <Types.h>
#include <Robot.h>

// buffer in and out can be identical, we use an intermediate internal buffer
// warning: theses functions are not reentrant
int		AudioCompressor_CompressFrame(BYTE *BufferIn, int lBufferIn, BYTE *BufferOut, int lBufferOut);
int		AudioCompressor_DecompressFrame(BYTE *BufferIn, int lBufferIn, BYTE *BufferOut, int lBufferOut);

#endif
