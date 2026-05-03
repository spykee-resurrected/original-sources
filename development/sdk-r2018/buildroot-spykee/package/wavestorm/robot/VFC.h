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

#ifndef _INC_VFC_H_
#define _INC_VFC_H_

#include <Types.h>

/*
 *	video frame container, handle video stream file .vfc containing separated images in the same format
 */

typedef struct
{
	FILE *File;
	char *Filename;
	int Width;
	int Height;
	int FrameRate;
	char *ImgFormat;
	
}TVFC;


/*
	ImgFormat should be one in this list:
	
	jpg
	raw:yuv420p
	raw:rgb888
	
*/

void	VFC_WriteClose(TVFC *VFC);
TVFC *	VFC_WriteOpen(char *Filename, int Width, int Height, int FrameRate, char *ImgFormat);
int		VFC_WriteFrame(TVFC *VFC, BYTE *Frame, int szFrame);

void	VFC_ReadClose(TVFC *VFC);
TVFC *	VFC_ReadOpen(char *Filename);
int		VFC_ReadFrame(TVFC *VFC, BYTE *Frame, int *pszFrame);
int		VFC_ReadRewind(TVFC *VFC);

#endif
