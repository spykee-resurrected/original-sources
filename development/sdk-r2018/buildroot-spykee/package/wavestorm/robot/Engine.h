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

#ifndef _INC_ENGINE_H_
#define _INC_ENGINE_H_

#include <Types.h>

typedef struct __attribute__ ((__packed__))
{
	BYTE	Type;
	DWORD	Value;
	
}TEngineMsg;

#define MESSAGE_TYPE_NONE				0
#define MESSAGE_TYPE_ACTIVATE			1
#define MESSAGE_TYPE_DEACTIVATE			2
#define MESSAGE_TYPE_BATTERY_CHARGED	3
#define MESSAGE_TYPE_BATTERY_LEVEL		4
#define MESSAGE_TYPE_CHARGE_STOP		5
#define MESSAGE_TYPE_BASE_FIND			6
#define MESSAGE_TYPE_BASE_FIND_CANCEL	7
#define MESSAGE_TYPE_BASE_NOT_FOUND		8
#define MESSAGE_TYPE_CHARGE_ON			9
#define MESSAGE_TYPE_CHARGE_OFF			10
#define MESSAGE_TYPE_MOVE				11
#define MESSAGE_TYPE_UPDATE				12
#define MESSAGE_TYPE_WATCHDOG			13
#define MESSAGE_TYPE_PLAY_SOUND			14
#define MESSAGE_TYPE_BATTERY_OFF		15


#endif
