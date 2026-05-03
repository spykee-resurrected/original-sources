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
 typedef struct __attribute__ ((__packed__)) {
	BYTE Type;
	DWORD Value;
} TEngineMsg;

#define MESSAGE_TYPE_NONE				0
/* -> robot
 * activation des services */
#define MESSAGE_TYPE_ACTIVATE			1
/* analog <-> robot
 * desactivation des services, répond le même message */
#define MESSAGE_TYPE_DEACTIVATE			2
/* -> robot 
 * fin recharge */
#define MESSAGE_TYPE_BATTERY_CHARGED	3
/* -> robot */
/* % charge batterie */
#define MESSAGE_TYPE_BATTERY_LEVEL		4
/* -> analog
 * fait sortir le robot de la base en fin de charge */
#define MESSAGE_TYPE_CHARGE_STOP		5
/* -> analog
 * début recherche base */
#define MESSAGE_TYPE_BASE_FIND			6
/* -> analog */
#define MESSAGE_TYPE_BASE_FIND_CANCEL	7
/* -> robot */
#define MESSAGE_TYPE_BASE_NOT_FOUND		8
/* -> robot
 * 	début de la charge */
#define MESSAGE_TYPE_CHARGE_ON			9
/* -> robot 
 * fin de charge */
#define MESSAGE_TYPE_CHARGE_OFF			10
/*	-> analog
 * transmet la valeur donné par l'utilisateur
 * Value = contient les informations à donné au moteurs. */
#define MESSAGE_TYPE_MOVE				11
/* -> analog
 * demande de renvoyer les messages nécessaires pour la mise à jour de l'état du robot.
 * 	Il y a plusieurs messages à envoyer successivement:
 * 	MESSAGE_TYPE_ACTIVATE / MESSAGE_TYPE_DEACTIVATE
 * 	MESSAGE_TYPE_CHARGE_ON / MESSAGE_TYPE_CHARGE_OFF */
#define MESSAGE_TYPE_UPDATE				12
/* for watchdog */
#define MESSAGE_TYPE_WATCHDOG			13
/* play sound whose id is in value */
#define MESSAGE_TYPE_PLAY_SOUND			14
/* -> robot, indicate that the battery switch is off*/
#define MESSAGE_TYPE_BATTERY_OFF        15

/* message for test/debug */
/* on/off charge */
#define MSG_CHARGE (2 | 0x80)
/* reply status */
#define MSG_STATUS (3 | 0x80)
/* IR detection enable */
#define MSG_IR_ENABLE (4 | 0x80)

#endif							/*  */
