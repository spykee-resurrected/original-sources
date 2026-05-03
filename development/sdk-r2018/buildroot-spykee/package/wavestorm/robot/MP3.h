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

#ifndef _INC_MP3_H_
#define _INC_MP3_H_

typedef int (*MP3WriteCallback)(int *Buffer, int nsBuffer, void *Parameter);
typedef void (*MP3CloseCallback)(void *Parameter);

void *	MP3_Open(char *Filename, int SampleRate, MP3WriteCallback WriteCallback, MP3CloseCallback CloseCallback, void *Parameter);
void	MP3_Close(void *Handle);

#endif
