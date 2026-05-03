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

#ifndef _INC_ROBOT_H_
#define _INC_ROBOT_H_

#include <Types.h>

#ifdef EMBEDDED /* dir sounds not writable */
#define MP3_DIR "/tmp/"
#else
#define MP3_DIR "sounds/"
#endif


#define SOUND_SAMPLE_RATE		16000
#define SOUND_BITS_PER_SAMPLE	16

#define IMG_WIDTH		320
#define IMG_HEIGHT		240
#define IMG_DEPTH		24
#define IMG_PIXELS		(IMG_WIDTH * IMG_HEIGHT)
#define IMG_SIZE_RGB24	(IMG_WIDTH * IMG_HEIGHT * IMG_DEPTH / 8)

#define ENGINE_READ_PORT		9001
#define ENGINE_WRITE_PORT		9002
#define PROTO_PORT_DISCOVER		9000
#define PROTO_PORT_TCP_LOCAL	9000

#define PACKET_SIGNATURE			"PK"
#define PACKET_HEADER_SIZE			5
#define PACKET_DATA_SIZE_MAX		(32*1024)

#define PACKET_TYPE_NONE				0
#define PACKET_TYPE_AUDIO				1
#define PACKET_TYPE_VIDEO				2
#define PACKET_TYPE_POWER				3
#define PACKET_TYPE_LED					4
#define PACKET_TYPE_MOVE				5
#define PACKET_TYPE_FILE				6
#define PACKET_TYPE_PLAY				7
#define PACKET_TYPE_STOP				8
#define PACKET_TYPE_VOLUME				9
#define PACKET_TYPE_AUTH_REQUEST		10
#define PACKET_TYPE_AUTH_REPLY			11
#define PACKET_TYPE_MUTE				12
#define PACKET_TYPE_CONFIG				13
#define PACKET_TYPE_WIRELESS_NETWORKS	14
#define PACKET_TYPE_STREAMCTL			15
#define PACKET_TYPE_ENGINE				16	// engine packets subtype can be found in Engine.h
#define PACKET_TYPE_LOG					17
#define PACKET_TYPE_MOTOR_SPEED			18

// use with PACKET_TYPE_STREAMCTL, from point of view of robot
#define STREAM_ID_NONE		0
#define STREAM_ID_VIDEO		1
#define STREAM_ID_AUDIO_IN	2	// => mic
#define STREAM_ID_AUDIO_OUT	3	// => speaker


#define ERROR_NONE					0
#define ERROR_AUTH_NOT_FOUND		1
#define ERROR_AUTH_INVALID_PASSWORD	2
#define ERROR_AUTH_REFUSED			3

#define IMAGE_FORMAT_NONE			0
#define IMAGE_FORMAT_JPEG			1
#define IMAGE_FORMAT_THEORA			2

#define SOUND_FORMAT_NONE			0
#define SOUND_FORMAT_MULAW_8KHZ		1
#define SOUND_FORMAT_16BITS_16KHZ	2

#define FILE_ID_SOUND_EVENT_0			 0
#define FILE_ID_SOUND_EVENT_1			 1
#define FILE_ID_SOUND_EVENT_2			 2
#define FILE_ID_SOUND_EVENT_3			 3
#define FILE_ID_SOUND_EVENT_4			 4
#define FILE_ID_SOUND_EVENT_5			 5
#define FILE_ID_SOUND_EVENT_6			 6
#define FILE_ID_SOUND_EVENT_7			 7
#define FILE_ID_SOUND_EVENT_SNAPSHOT	 16
#define FILE_ID_SOUND_EVENT_RECORD		 17
#define FILE_ID_SOUND_EVENT_BIP          FILE_ID_SOUND_EVENT_RECORD
#define FILE_ID_SOUND_EVENT_BIPBIP		 18
#define FILE_ID_SOUND_EVENT_BIPBIPBIP	 19
#define FILE_ID_SOUND_EVENT_BIPBIPBIPBIP 20

#define FILE_ID_MUSIC					64
#define FILE_ID_CONFIG					65
#define FILE_ID_FIRMWARE				66

// SENDFILE_FLAG can contain BEGIN and END at the same time
#define SENDFILE_FLAG_NONE				0
#define SENDFILE_FLAG_BEGIN				1
#define SENDFILE_FLAG_END				2

extern char *AudioOutputDevice;

#endif
