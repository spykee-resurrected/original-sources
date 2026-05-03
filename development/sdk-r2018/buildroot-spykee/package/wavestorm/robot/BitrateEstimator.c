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

#include <BitrateEstimator.h>
#include <TimeTools.h>
#include <Log.h>


TBitrateEstimator * BitrateEstimator_Open(void)
{
	TBitrateEstimator *Estimator;
	
	Estimator = malloc(sizeof(TBitrateEstimator));
	memset(Estimator, 0, sizeof(TBitrateEstimator));
	
	Estimator->dwLastProcessTick = Time_GetTick();
	
	return Estimator;
}


void BitrateEstimator_Close(TBitrateEstimator *Estimator)
{
	if(Estimator)
		free(Estimator);
}


void BitrateEstimator_Update(TBitrateEstimator *Estimator, uint32 Bytes)
{
	uint32 dwNow, dwDelay;
	
	if(!Estimator)
		return;
	
	Estimator->Bytes += Bytes;
	
	dwNow = Time_GetTick();
	dwDelay = Time_GetRelativeTick(dwNow, Estimator->dwLastProcessTick);
	if(dwDelay < 1000)
		return;
	
	// by doing this calculus, we have a precision of 10 B/s and are limited to a maximum birate of (2^32 / 100) B/s
	Estimator->dwAvgByteRate = (Estimator->Bytes * 100) / (dwDelay / 10);
	Estimator->dwAvgByteRateF0 = (2 * Estimator->dwAvgByteRateF0 + 3 * Estimator->dwAvgByteRate) / 5;
	Estimator->dwAvgByteRateF1 = (5 * Estimator->dwAvgByteRateF1 + 2 * Estimator->dwAvgByteRateF0) / 7;
	
	Estimator->Bytes = 0;
	Estimator->dwLastProcessTick = dwNow;
}
