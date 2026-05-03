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

/* $Id: atp.c 1825 2008-03-24 15:14:10Z bagland $ */
/* refactorized from cvigny code */

#include <string.h>
#include <sys/time.h>
#include <signal.h>
#include <unistd.h>

#include "atp.h"
#include "log.h"
#include "analog.h"
#include "Engine.h"
#include "uart.h"
#include "misc.h"

struct atp_state atp;

static void atp_dump(int sig);

/**
 *  This function is used to re/initialize the autoparking state to start from scratch when reactivated
 */
int atp_init(struct state *state) {
	struct timeval tv;
	int ret;
	
	log_msg(LOG_DEBUG, "atp_init");
	memset(&atp, 0, sizeof(atp));
	gettimeofday(&tv, NULL);
	atp.timer = tv.tv_sec;
	signal(SIGUSR2, atp_dump);
	
	/* get initial atp state */
	usleep(100000);
	if ((ret = uart_status(state->fd_uart, &state->status)) < 0) {
		return ret;
	}
	
	if (at_center(state->status.leds)) {
		state->state = ATP_FORWARD;
		atp.last_dir = 0;
		atp.last_leds = state->status.leds;
	} else if (at_right(state->status.leds)) {
		state->state = ATP_SEARCH;
		atp.last_dir = ATP_MOVE_RIGHT;
		atp.last_leds = state->status.leds;
	} else if (at_left(state->status.leds)) {
		atp.last_dir = ATP_MOVE_LEFT;
		state->state = ATP_SEARCH;
		atp.last_leds = state->status.leds;
	} else {
		state->state = ATP_SEARCH;
		atp.last_dir = 0;
	}
	
	atp.speed = 1.0;
	log_msg(LOG_DEBUG, "atp_init: (0x%x)/(0x%x,0x%x)", state->state, atp.last_dir, state->status.leds);
	return 0;
}

/**
 * This function takes a infrared led value to detect how many leds are actually detected
 * @return The number of leds detected
 */
static int leds_count(char value) {
	return !!(value & LED_LN) + !!(value & LED_LF) + !!(value & LED_RN) + !!(value & LED_RF); 
}

/* SIGUSR2 signal handler */
static void atp_dump(int sig) {
	log_msg(LOG_NOTICE, "atp_state: 0x%x 0x%x 0x%x 0x%x 0x%x 0x%x", atp.max_leds, atp.last_leds, atp.timer, atp.last_dir, atp.repeat, atp.leds_seen);
}

/**
 * Function doing the search of the signal for detecting the base
 * @param msg The byte that will be used to determine the motor mode
 */
int atp_search_signal(char *msg, struct state *state) {
	struct timeval tv;
	/*
	 ** The behaviour we want here:
	 **   Start turning, read the led detection values, when the values passes from 0000 to an number Back to 0000 then stop
	 */

	gettimeofday(&tv, NULL);
	
	log_msg(LOG_DEBUG, "atp_search_signal (%d,0x%x,0x%x,0x%x,0x%x,0x%x)", atp.timer, state->status.leds, atp.last_leds, atp.last_dir, atp.prev_leds, atp.max_leds);
	
	/* We must turn to possibly detect the IR signal */
	/* go in the same direction we already were, else turn right */
	if (atp.last_dir == ATP_MOVE_RIGHT || atp.last_dir == ATP_MOVE_LEFT) {
		*msg = atp.last_dir;
	} else {
		*msg = ATP_MOVE_RIGHT;
		atp.last_dir = *msg;	
	}
	
	if (atp.timeback && !state->status.leds && atp.timeback+atp.delay < msec_tv(tv)) {
		log_msg(LOG_DEBUG, "atp_ switching");
		atp.timeback = msec_tv(tv);
		atp.delay+=500;
		*msg = (*msg == ATP_MOVE_RIGHT) ? (ATP_MOVE_LEFT) : (ATP_MOVE_RIGHT);
		atp.last_dir = *msg;
		*msg = ATP_MOVE_BACKWARD;
	}

	/* some leds where detected */
	if (state->status.leds) {
		atp.last_leds = state->status.leds;
		atp.leds_seen = 1;
		if (!(state->status.leds & 0x6)) {
			/* at center or changed side */
			state->state = ATP_FORWARD;
			atp.last_dir = *msg;
			*msg = ATP_MOVE_STILL;
			atp.timer = tv.tv_sec;
		} else {
			if (at_center(state->status.leds) || (at_right(atp.max_leds) && at_left(state->status.leds)) || (at_left(atp.max_leds) && at_right(state->status.leds))) {
				/* at center or changed side */
				state->state = ATP_FORWARD;
				atp.last_dir = *msg;
				*msg = ATP_MOVE_STILL;
				atp.timer = tv.tv_sec;
			} else if (leds_count(state->status.leds) > leds_count(atp.max_leds)) {
				/* better signal */ 
				atp.max_leds = state->status.leds;
			} else if (leds_count(state->status.leds) < leds_count(atp.prev_leds)) {
				/* worse signal, stop searching */
				/* don't move at this time */
				state->state = ATP_FORWARD;
				atp.last_dir = *msg;
				*msg = ATP_MOVE_STILL;
				atp.timer = tv.tv_sec; 
			}
		}
	} else if (atp.prev_leds) { /* we did detected some leds, but we don't see them anymore */
		/* switch direction */
		if (atp.last_dir == ATP_MOVE_RIGHT) {
			*msg = ATP_MOVE_LEFT;	
		} else {
			*msg = ATP_MOVE_RIGHT;
		}
		atp.last_dir = *msg;
		*msg = ATP_MOVE_BACKWARD;
		state->state = ATP_GO_BACK;
		atp.timer = tv.tv_sec;
		atp.leds_seen = 0;
		atp.timeback = msec_tv(tv);
		atp.delay = 500;
	}
	
	/* we didn't see any leds */
	if (!atp.last_leds && atp.timer + 15 < tv.tv_sec) {
		*msg = ATP_MOVE_STILL;
		state->state = ATP_NO_DET;	
	} 
	
	atp.prev_leds = state->status.leds;
	
	return 0;
}

/**
 * Function going back to the last signal detected
 * @param msg The byte that will be used to determine the motor mode
 */
int atp_back_to_signal(char *msg, struct state *state) {
	struct timeval tv;
	
	gettimeofday(&tv, NULL);
	log_msg(LOG_DEBUG, "atp_back_to_signal (%d,0x%x,0x%x,%x)", atp.timer, state->status.leds, atp.last_leds, atp.leds_seen);
	
	if (state->status.leds) {
		atp.leds_seen = 1;
		atp.last_leds = state->status.leds;
	}

	if (tv.tv_sec > atp.timer+15) {
		/* leds not found again, I hate those cats ... */
		log_msg(LOG_NOTICE, "atp_back can't find the base again");
		state->state = ATP_NO_DET;
		*msg = ATP_MOVE_STILL;
	} else {
		log_msg(LOG_DEBUG, "atp_back SEARCHING SIGNAL 0x%x 0x%x 0x%x", atp.max_leds, state->status.leds, atp.leds_seen);
		*msg = atp.last_dir;
		if (atp.timeback && !state->status.leds && atp.timeback+atp.delay < msec_tv(tv)) {
			log_msg(LOG_DEBUG, "atp_ switching");
			atp.timeback = msec_tv(tv);
			atp.delay+=500;
			*msg = (*msg == ATP_MOVE_RIGHT) ? (ATP_MOVE_LEFT) : (ATP_MOVE_RIGHT);
			atp.last_dir = *msg;
		} else if (at_center(state->status.leds) || atp.max_leds == (char) state->status.leds || leds_count(atp.max_leds) < leds_count(state->status.leds)|| (at_right(atp.max_leds) && at_left(state->status.leds)) || (at_left(atp.max_leds) && at_right(state->status.leds))) {
			/* Got the signal back */
			state->state = ATP_FORWARD;
			*msg = (*msg == ATP_MOVE_LEFT) ? ATP_MOVE_RIGHT : ATP_MOVE_LEFT;
			atp.delay /= 2;
		} else if (state->status.leds == 0 && atp.leds_seen) {
			/* we don't see leds any more, switch direction */
			if (atp.last_dir == ATP_MOVE_RIGHT) {
				*msg = ATP_MOVE_LEFT;	
			} else if (atp.last_dir == ATP_MOVE_LEFT) {
				*msg = ATP_MOVE_RIGHT;
			}
			atp.leds_seen = 0;
		}
		atp.last_dir = *msg;
	}
	
	atp.prev_leds = state->status.leds;
	return 0;
}


/** 
 * Function wich makes the robot go to the base
 * @param msg The byte that will be used to determine the motor mode
 */
int atp_go_forward(char *msg, struct state *state) {
	struct timeval tv;
	
	log_msg(LOG_DEBUG, "atp_go_forward (%d,0x%x,0x%x,0x%x/%d,%x)", atp.timer, state->status.leds, atp.last_leds, atp.last_dir, atp.repeat, atp.leds_seen);
	
	gettimeofday(&tv, NULL);
	
	atp.prev_leds = state->status.leds;
	
	if (at_center(state->status.leds)) {
		/* En avant toute */
		log_msg(LOG_DEBUG, "atp_go_forward 1");
		*msg = ATP_MOVE_BACKWARD;
		atp.last_dir = *msg;
		atp.last_leds = state->status.leds;
		return 0;
	}
	
	/* did we lost the signal ? */
	if (state->status.leds == 0x0) {
		atp.leds_seen = 0;
		atp.timeback = msec_tv(tv);
		atp.delay = 500;
		if (at_right(atp.last_leds)) {
			log_msg(LOG_DEBUG, "atp_go_forward 2");
			*msg = ATP_MOVE_BACKWARD;
			state->state = ATP_SEARCH;
			atp.timer = tv.tv_sec;
			atp.max_leds = 0;
			atp.last_dir = ATP_MOVE_RIGHT;
		} else if (at_left(atp.last_leds)) {
			log_msg(LOG_DEBUG, "atp_go_forward 3");
			*msg = ATP_MOVE_BACKWARD;
			state->state = ATP_SEARCH;
			atp.timer = tv.tv_sec;
			atp.max_leds = 0;
			atp.last_dir = ATP_MOVE_LEFT;
		} else {
			log_msg(LOG_DEBUG, "atp_go_forward 4");
			*msg = ATP_MOVE_BACKWARD;
			state->state = ATP_SEARCH;
			atp.max_leds = 0;
			atp.timer = tv.tv_sec;
			atp.last_dir = ATP_MOVE_LEFT;
		}
		
		log_msg(LOG_DEBUG, "atp: lost signal ...");
		return 300;
	}
	
	atp.leds_seen = 1;
	
	if (at_left(state->status.leds)) {
		log_msg(LOG_DEBUG, "atp_go_forward 5");
		*msg = ATP_MOVE_LEFT; 
	} else if (at_right(state->status.leds)) {
		log_msg(LOG_DEBUG, "atp_go_forward 6");
		*msg = ATP_MOVE_RIGHT;
	}
	
	if (atp.last_dir == *msg) {
		log_msg(LOG_DEBUG, "atp_go_forward 7");
		atp.repeat++;
		if (atp.repeat > 3) {
			log_msg(LOG_DEBUG, "atp_go_forward 8");
			*msg = ATP_MOVE_BACKWARD;
			atp.repeat = 0;
		}
	}
	
	atp.last_dir = *msg;
	atp.last_leds = state->status.leds;
	return 0;
}
