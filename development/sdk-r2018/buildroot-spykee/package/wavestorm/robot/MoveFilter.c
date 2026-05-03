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

#include <Log.h>
#include <TimeTools.h>

#define MOVE_UPDATE_DELAY	250

static DWORD dwLastSmooth = 0;
static DWORD dwLastFeed = 0;
static int MoveFilterArray[] = {95, 90, 80, 70, 50, 25, 0};
static int lMoveFilterArray = sizeof(MoveFilterArray) / sizeof(int);
static int LeftRefCurrent = 0;
static int LeftRefOld = 0;
static int RightRefCurrent = 0;
static int RightRefOld = 0;


void MoveFilter_Reset(void)
{
	TRACE();
	
	LeftRefCurrent = 0;
	LeftRefOld = 0;
	RightRefCurrent = 0;
	RightRefOld = 0;
	
	dwLastSmooth = 0;
	dwLastFeed = 0;
}


void MoveFilter_Feed(int Left100, int Right100)
{
	LOG_DEBUG("move filter: feed: [%03d => %03d]  [%03d => %03d]\n", LeftRefCurrent, Left100, RightRefCurrent, Right100);
	
	LeftRefOld = LeftRefCurrent;
	LeftRefCurrent = Left100;
	
	RightRefOld = RightRefCurrent;
	RightRefCurrent = Right100;
	
	dwLastFeed = Time_GetTick();
}


int MoveFilter_GetSmoothedValues(int *pLeft100, int *pRight100)
{
	DWORD dwNow = Time_GetTick();
	int Index;
	
	if(dwNow - dwLastFeed < MOVE_UPDATE_DELAY)
		return 0;
	
	if(dwNow - dwLastSmooth < MOVE_UPDATE_DELAY)
		return 0;
	
	dwLastSmooth = dwNow;
	
	Index = ((int)(dwNow - dwLastFeed)) / MOVE_UPDATE_DELAY;
	
	LOG_DEBUG("move filter: smooth(%d)\n", Index);
	
	if(Index >= lMoveFilterArray)
	{
		*pLeft100 = 0;
		*pRight100 = 0;
		return 1;
	}
	
	*pLeft100 = (LeftRefCurrent * MoveFilterArray[Index]) / 100;
	*pRight100 = (RightRefCurrent * MoveFilterArray[Index]) / 100;
	
	return 1;
}
