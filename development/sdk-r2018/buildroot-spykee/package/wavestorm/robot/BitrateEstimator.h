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

#ifndef _INC_BITRATE_ESTIMATOR_H_
#define _INC_BITRATE_ESTIMATOR_H_

#include <Types.h>

typedef struct
{
	uint32	dwLastProcessTick;
	uint32	Bytes;
	uint32	dwAvgByteRate;		//	last bitrate processed
	uint32	dwAvgByteRateF0;	//	bitrate with fast filter
	uint32	dwAvgByteRateF1;	//	bitrate with slow filter
	
}TBitrateEstimator;


TBitrateEstimator *	BitrateEstimator_Open(void);
void				BitrateEstimator_Close(TBitrateEstimator *Estimator);

void				BitrateEstimator_Update(TBitrateEstimator *Estimator, uint32 Bytes);

#define	BitrateEstimator_GetAvgByteRate(Estimator)		((Estimator)->dwAvgByteRate)
#define	BitrateEstimator_GetAvgByteRateF0(Estimator)	((Estimator)->dwAvgByteRateF0)
#define	BitrateEstimator_GetAvgByteRateF1(Estimator)	((Estimator)->dwAvgByteRateF1)
//#define	BitrateEstimator_GetAvgByteRate_FastRaise(Estimator)	MAX(((Estimator)->dwAvgByteRateF1),((Estimator)->dwAvgByteRate))
//#define	BitrateEstimator_GetAvgByteRate_FastFall(Estimator)		MIN(((Estimator)->dwAvgByteRateF1),((Estimator)->dwAvgByteRate))

#endif
