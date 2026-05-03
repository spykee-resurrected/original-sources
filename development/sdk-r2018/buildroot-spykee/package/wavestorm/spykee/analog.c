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

/* $Id: analog.c 2016 2008-07-30 11:21:14Z bagland $ */
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/time.h>
#include <unistd.h>
#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <signal.h>
#include <setjmp.h>

#include "analog.h"
#include "uart.h"
#include "log.h"
#include "Engine.h"
#include "Robot.h"
#include "misc.h"
#include "atp.h"
#include "cfg.h"
#include "batterie/batterie.h"
#include "ledsd.h"
#include "batt_level.h"
#include "misc_robot.h"

static struct state state;
static struct motor motor;
static struct batt_alg batt_alg;


#define BATTERY_UPDATE 2 /* in seconds */
#define MOTOR_CUTOFF_DELAY 1000 /* in ms */
#define BATTERY_WAIT_INTERVAL (15*60) /* minimun time to wait for battery to cool down between 2 charges in seconds */

/* for c8051f33x communication errors */
static jmp_buf jmp_env;

static struct curve *batt_charge = NULL;
static int restart_atp = 0;

static void get_new_state(int fd_uart, struct state *new);
static void do_charge(int fd_uart, int value);
static int handle_event(int fd_uart);

static void signal_dump_status(int sig) {
	log_msg(LOG_NOTICE, "state.v_batt:%f, state.v_base:%f, state.button:%d, state.charge:%d, state.state:%x, temp:%f", state.status.v_batt, state.status.v_base, state.status.button, state.status.charge, state.state, state.status.temp);
	log_msg(LOG_NOTICE, "dir_l: %d, dir_r: %d, left:%d, right:%d", motor.dir_left, motor.dir_right, motor.left, motor.right);
}

/* trap SIGTERM, SIGINT to trigger atexit registered function */
static void signal_quit(int sig) {
	exit(0);
}

static inline int charge_condition(struct state *state, struct timeval *now) {
	return state->status.v_batt < batt_alg.batt_start_max /* isn't the battery too charged */\
		&& state->status.v_batt > batt_alg.batt_min  /* is there a battery */ \
		&& state->status.v_base > batt_alg.base_min  /* is the base voltage enough */\
		&& state->status.button  /* are we on the base */\
	    && (now->tv_sec - state->t_charge_done_base) > batt_alg.t_his /* do not recharge too often when we stay on the base */\
		&& (now->tv_sec - state->t_charge_done_full) > batt_alg.t_delay; /* do not recharge too often, or the battery will get too hot */ 
}



/* 50 => 0x50, 100 => 0x1 */
/* proximity == 1 => slow down */
static unsigned char motor_to_pwm(int motor, char proximity, float speed, float v_batt) {
	int val;
	
	if (proximity) {
		motor *= 0.75;
	}
	motor *= speed;
	
	//val = 0xFF - (0xFF - (-1.58*abs(motor)+159)) * 10.0/v_batt;
	//val = (-1.58*abs(motor)+159);
	//val  = 256 - (256 - val) * 10.0/v_batt;
	val  = 256 - 10.0/v_batt * (256 - 159 + 1.58 * abs(motor));
	
	if (val >= 0xFF) {
		val = 0xFE;
	} else if (val < 0) {
		val = 1;
	}
		
	return 	(unsigned char) val;
}

static void charge_start(int fd_uart, struct state *st) {
	struct timeval tv;
	batt_init(&batt_charge, 15, 0.99, 0.01);
	st->state = CHARGING | ON_BASE;
	do_charge(fd_uart, 1);
	msg_robot(MESSAGE_TYPE_CHARGE_ON, 0);
	gettimeofday(&tv, NULL);
	st->last_charge = tv.tv_sec;
	log_msg(LOG_NOTICE, "Starting charge");
	st->last_level = 0;
}

static void send_battery_charge(struct state *state) {
	int perc;
	
	if (state->state & CHARGING) {
		perc = perc_recharge(state->status.v_batt, state->last_batt_level);
	} else {
		perc = perc_charge();
		if (!(state->state & ON_BASE)) {
			state->last_batt_level = perc;
		} else {
			if (perc < batt_alg.low_batt) {
				msg_leds("low_battery");
			} else {
				msg_leds("default");
			}
		}
	}
	msg_robot(MESSAGE_TYPE_BATTERY_LEVEL, perc);
	log_msg(LOG_DEBUG, "send battery level %f/%d/%d/%f", state->status.v_batt, perc, abs(motor.left) + abs(motor.right), state->status.temp);
}

static void get_batt_alg(void) {
	char *batt_alg_var = NULL;
	
	batt_alg_var = cfg_get("batt_alg");
	
	if (batt_alg_var == NULL) {
		goto err;
	}
	
	if (sscanf(batt_alg_var, "%f:%f:%f:%d:%d:%d:%d", &batt_alg.base_min, &batt_alg.batt_min, &batt_alg.batt_start_max, &batt_alg.t_his, &batt_alg.low_batt, &batt_alg.t_delay, &batt_alg.batt_level_max_cutoff) != 8) {
		goto err;	
	}
	
	free(batt_alg_var);
	return;

err:
	free(batt_alg_var);
	log_msg(LOG_ERR, "no value found for batt_alg");
	batt_alg.base_min = 13.0f;
	batt_alg.batt_min = 0.1f;
	batt_alg.batt_start_max = 11.4f;
	batt_alg.t_his =  604800; /* 7 days */
	batt_alg.low_batt =  20;
	batt_alg.t_delay = BATTERY_WAIT_INTERVAL;
	batt_alg.batt_level_max_cutoff = 90;
}


static void c8051f33x_reset(void) {
	system("echo 1 > /sys/class/c2port/c2port0/access"); 
	system("echo 1 > /sys/class/c2port/c2port0/reset"); 
	system("echo 0 > /sys/class/c2port/c2port0/access"); 
}

/* return 0 if ok */
static int handle_uart_msg(int fd_uart, char byte) {
	if (byte & BUTTON_PRESSED) { /* button pressed */
		state.status.button = !(byte & 0x40);
		log_msg(LOG_NOTICE, "button is now %s", state.status.button?"on":"off");
		if (handle_event(fd_uart) < 0) {
			longjmp(jmp_env, -1);
		}
	}
	
	return 0;
}

static void exit_function(void) {
	log_msg(LOG_NOTICE, "analog exiting");	
	c8051f33x_reset();
}

static int do_motor(int fd_uart, int dir_l, int dir_r, int val_l, int val_r) {
	log_msg(LOG_DEBUG, "motor :(%d,%d,%d,%d)", dir_l, dir_r, val_l, val_r);
	
	/* motor hasn't changed */
	/*
	 * if (dir_l == motor.dir_left && dir_r == motor.dir_right && val_l == motor.left && val_r == motor.right) {
		return 0;
	}
	*/
	
	motor.dir_left = dir_l;
	motor.dir_right = dir_r;
	motor.right = val_r;
	motor.left = val_l;

	return uart_motor(fd_uart, dir_l, dir_r, val_l, val_r);
}

int msg_leds(const char *msg) {
	int sock;
	struct sockaddr_in sockaddr_to;

	/* setup socket */
	if ((sock = socket(PF_INET, SOCK_DGRAM, 0)) == -1) {
		perror("socket");
		return -1;
	}

	sockaddr_to.sin_family = AF_INET;
	sockaddr_to.sin_port = htons(LEDSD_PORT);
	sockaddr_to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	
	/* non blocking socket */
	set_nonblock_flag(sock, 1);

	sendto(sock, msg, strlen(msg), O_NONBLOCK, (struct sockaddr *) &sockaddr_to, sizeof(struct sockaddr_in));
	close(sock);
	return 0;
}
	
	

/* return 0 if ok, > 0 for timeout value */
/* < 0 => error */
static int handle_user_msg(int fd_uart, TEngineMsg msg, struct sockaddr_in *from) {
	int magl, magr;
	signed short le, ri;
	int ret;
	int fd_sock;
	struct timeval tv;
	
	gettimeofday(&tv, NULL);

	switch (msg.Type) {
		case MESSAGE_TYPE_MOVE:
			if (!(state.state & MOVING)) {
				log_msg(LOG_DEBUG, "not moving, ignoring move commands");
				return 0;
			}
			/* arbitrary mappings */
			le = (signed short) ((msg.Value & 0xFFFF0000) >> 16);
			ri = (signed short) (msg.Value & 0xFFFF);
			
			if (le == 0) {
				magl = 0;
			} else { 
				/* 50 => 0x50, 100 => 0x1 */
				magl = motor_to_pwm(le, 0, 1.0, state.status.v_batt);
			}
			
			if (ri == 0) {
				magr = 0;
			} else {
				/* 50 => 0x50, 100 => 0x1 */
				magr = motor_to_pwm(ri, 0, 1.0, state.status.v_batt);
			}
			state.last_motor = msec_tv(tv);
			return do_motor(fd_uart, (le < 0) ? 1 : 0, (ri < 0) ? 1 : 0, magl, magr);
		case MESSAGE_TYPE_UPDATE:
			if (state.state & ON_BASE) {
				msg_robot(MESSAGE_TYPE_DEACTIVATE, 0);
				msg_leds("deactivate");
				if (state.status.v_batt < batt_alg.batt_min) {
					msg_robot(MESSAGE_TYPE_BATTERY_OFF, 0);
				}
				if (state.state & CHARGING) {
					msg_robot(MESSAGE_TYPE_CHARGE_ON, 0);
				} else {
					msg_robot(MESSAGE_TYPE_CHARGE_OFF, 0);	
				}	
			} else {
				msg_robot(MESSAGE_TYPE_ACTIVATE, 0);
				msg_robot(MESSAGE_TYPE_CHARGE_OFF, 0);
				msg_leds("activate");
			}
			state.last_level = 0;
			break;
		case MESSAGE_TYPE_BASE_FIND:
			if (state.state & MOVING) {
				/* start id detecting */
				if ((ret = uart_ir_enable(fd_uart, 1)) < 0) {
					return ret;
				}
				/* stop motors */
				if ((ret = do_motor(fd_uart, 0, 0, 0x0, 0x0)) < 0) {
					return ret;
				}
				/* this set the state as well */
				if (atp_init(&state) < 0) {
					return -1;
				}
				log_msg(LOG_NOTICE, "moving->atp");
			}	
			break;
		case MESSAGE_TYPE_BASE_FIND_CANCEL:
			if (state.state & ATP) {
				log_msg(LOG_INFO, "atp->moving // user cancel");
				state.state = MOVING;
				/* stop motors */
				if ((ret = do_motor(fd_uart, 0, 0, 0x0, 0x0)) < 0) {
					return ret;
				}
				if ((ret = uart_ir_enable(fd_uart, 0)) < 0) {
					return ret;
				}
			}
			break;
		case MESSAGE_TYPE_DEACTIVATE:
			/* do nothing */
			break;
		case MESSAGE_TYPE_CHARGE_STOP:
			if (state.state & ON_BASE) {
				int perc;
				state.state = LEAVING;
				state.t_leaving = tv.tv_sec*1000+tv.tv_usec/1000;
				log_msg(LOG_NOTICE, "leaving base");
				perc = -perc_recharge(state.status.v_batt, state.last_batt_level);
	   			if ((state.state & CHARGING) && perc > batt_alg.batt_level_max_cutoff) {
					state.t_charge_done_full = tv.tv_sec;
				}
 				do_charge(fd_uart, 0);
				msg_robot(MESSAGE_TYPE_CHARGE_OFF, 0);
				if ((ret = do_motor(fd_uart, 0, 0, 0x35, 0x35)) < 0) {
					return ret;
				}
				return 1000;
			}
			break;
		case MSG_STATUS: {
			struct uart_status status;
			if (from) {
				if ((ret = uart_status(fd_uart, &status)) < 0) {
					return ret;
				}
				/* setup sock udp */
			   if ((fd_sock = socket(PF_INET, SOCK_DGRAM, 0)) == -1) {
					perror("udp socket");
					return 1;
				}
				while ((ret = sendto(fd_sock, &status, sizeof(struct uart_status), 0, (struct sockaddr *) from, sizeof(struct sockaddr_in))) == -1 && errno == EINTR);
				if (ret == -1) {
					log_msg(LOG_ERR, "sendto msg_status");
				}
				close(fd_sock);
			}
			}
			break;
		case MSG_CHARGE:
			if ((ret = uart_charge(fd_uart, msg.Value)) < 0) {
				return ret;	
			}
			break;
		case MSG_IR_ENABLE:
			if ((ret = uart_ir_enable(fd_uart, msg.Value)) < 0) {
				return ret;	
			}
			break;
		case MESSAGE_TYPE_WATCHDOG:	{
			if (from) {
				int ret;
				int sock = socket(PF_INET, SOCK_DGRAM, 0);
				TEngineMsg pong;
				log_msg(LOG_DEBUG, "received watchdog ping");
				if (sock < 0) {
					log_perror(LOG_ERR, "... socket call");
					return 0;
				}
				
				pong.Type = MESSAGE_TYPE_WATCHDOG;
				while ((ret = sendto(sock, &pong, sizeof(TEngineMsg), 0, (struct sockaddr *) from, sizeof(struct sockaddr_in)) == -1) && errno == EINTR);
				if (ret == -1) {
					log_perror(LOG_ERR,"watchdog sendto");
				}
				close(sock);
			}
		}
			break;
		default:
			log_msg(LOG_ERR, "unknow message type (%x)", msg.Type);
			break;
	}

	return 0;
}

static void get_new_state(int fd_uart, struct state *new) {
	int ret;

	memcpy((void *) new, (void *) &state, sizeof(struct state));
	
	if ((ret = uart_status(fd_uart, &new->status)) < 0) {
		longjmp(jmp_env, ret);
	}
	
	
	if (new->state & ATP_ALL)
		log_msg(LOG_DEBUG, "leds:0x%x", new->status.leds);
}

static void do_charge(int fd_uart, int value) {

	if (value) {
		log_msg(LOG_NOTICE, "Starting battery charge");
	} else {
		log_msg(LOG_NOTICE, "Stopping battery charge");
	}
	
	if (uart_charge(fd_uart, value) < 0) {
		longjmp(jmp_env, -1);
	}
	
	state.status.charge = value;
}

/* return msecs to wait for next update status */ 
int handle_event(int fd_uart) {
	struct state new;
	int timeout, ret;
	struct timeval tv;
	
	get_new_state(fd_uart, &new);
	gettimeofday(&tv, NULL);
	
	acc_level(new.status.v_batt, abs(motor.left) + abs(motor.right));
	
	if (tv.tv_sec > new.last_level+BATTERY_UPDATE) {
		new.last_level = tv.tv_sec;
		send_battery_charge(&new);
	}
	
	if (new.state & LEAVING) {
		if ((!new.status.button && new.status.v_base < batt_alg.base_min) || msec_tv(tv) > new.t_leaving+500) {
			log_msg(LOG_NOTICE, "left the base // user action");
			/* stop motor */
			if ((ret = do_motor(fd_uart, 0, 0, 0x0, 0x0)) < 0) {
				return ret;
			}
			new.state = MOVING;
			new.t_charge_done_base = 0;
			msg_robot(MESSAGE_TYPE_ACTIVATE, 0);
			msg_leds("activate");
			new.last_level = 0;
			timeout = 1000;
			goto end;
		}
		/* anyway we didn't leave the base yet */
		timeout = 0;
		goto end;
	} else if (new.state & CHARGING) {
		if (!new.status.button || new.status.v_base < batt_alg.base_min || new.status.v_batt < batt_alg.batt_min) {
			/* button is now off, or base off */
			/* stop charging */
			do_charge(fd_uart, 0);
			batt_free(batt_charge);
			log_msg(LOG_NOTICE, "charging->on_base");
			msg_robot(MESSAGE_TYPE_CHARGE_OFF, 0);
			new.last_level = 0;
			new.state = ON_BASE;
			new.t_charge_done_full = tv.tv_sec;
		}
		if (tv.tv_sec > new.last_charge+10) {
			new.last_charge = tv.tv_sec; 
			if (batt_add_sample(batt_charge, new.status.v_batt) == BATT_END) {
				new.state &= ~CHARGING;
    			msg_robot(MESSAGE_TYPE_BATTERY_CHARGED, 0);
    			msg_robot(MESSAGE_TYPE_CHARGE_OFF, 0);
    			batt_free(batt_charge);
    			batt_charge = NULL;
    			new.t_charge_done_base = tv.tv_sec;
    			do_charge(fd_uart, 0);
    			log_msg(LOG_NOTICE, "Battery charged");
    			new.last_level = 0;
			}
		}
			
		timeout = 1000;
		goto end;
	} else if (new.state & ON_BASE) {
		if (!new.status.button && new.status.v_base < batt_alg.base_min) {
			/* button is now off, or base off */
			/* stop charging */
			log_msg(LOG_NOTICE, "on-base->moving");
			msg_robot(MESSAGE_TYPE_ACTIVATE, 0);
			msg_leds("activate");
			new.state = MOVING;
			new.t_charge_done_base = 0;
			new.last_level = 0;
		} else if (charge_condition(&new, &tv)) {
			/* start charging */
			log_msg(LOG_NOTICE, "on_base->charging");
			charge_start(fd_uart, &new);
			new.last_level = 0;
		}
		timeout = 1000;
		goto end;
	} else if (new.state & MOVING) {
		if (new.status.button && new.status.v_base > batt_alg.base_min) {
			msg_robot(MESSAGE_TYPE_DEACTIVATE, 0);
			if (new.status.v_batt < batt_alg.batt_min) {
				msg_robot(MESSAGE_TYPE_BATTERY_OFF, 0);
			}
			msg_leds("deactivate");
			log_msg(LOG_NOTICE, "moving->base");
			new.state = ON_BASE;
			/* stop motor */
			if ((ret = do_motor(fd_uart, 0, 0, 0x0, 0x0)) < 0) {
				return ret;
			}
			if (charge_condition(&new, &tv)) {
				/* start charging */
				charge_start(fd_uart, &new);
			}
		} else if (msec_tv(tv) > new.last_motor + MOTOR_CUTOFF_DELAY) {
			/* cut off motor if we haven't received a move command in MOTOR_CUTOFF_DELAY msec */
			if ((ret = do_motor(fd_uart, 0, 0, 0, 0)) < 0) {
				return ret;
			}
		}
		timeout = 1000;
		goto end;
	} else if (new.state & ATP) {
		char move;
		int left, right, le, ri;
		int ret;
		int atp_ret;
		
		if (new.status.button && new.status.v_base > batt_alg.base_min) {
			/* stop motor */
			if ((ret = do_motor(fd_uart ,0, 0, 0x0, 0x0)) < 0) {
				return ret;
			}
			
			log_msg(LOG_NOTICE, "atp->base");
			/* we found the base */
			new.state = ON_BASE;
			msg_robot(MESSAGE_TYPE_DEACTIVATE, 0);
			if (new.status.v_batt < batt_alg.batt_min) {
				msg_robot(MESSAGE_TYPE_BATTERY_OFF, 0);
			}
			msg_leds("deactivate");
			if (charge_condition(&new, &tv)) { /* should we start charging then ? */
				/* start charging */
				charge_start(fd_uart, &new);
			}
			timeout = 1000;
			goto end;
		}
		
		log_msg(LOG_DEBUG, "atp state is: %x", state.state);
		
		/* yeah we are near the base */
		/* go slowly now */
		if (state.status.leds & 0x6) {
			atp.proximity = 1;
		}
		
		switch (new.state) {
			/* branch to appropriate atp mode */
			case ATP_SEARCH:
				atp_ret = atp_search_signal(&move, &new);
				break;
			case ATP_GO_BACK:
				/* FIXME if the signal is never found again ... do something */
				atp_ret = atp_back_to_signal(&move, &new);
				break;
			case ATP_FORWARD:
				atp_ret = atp_go_forward(&move, &new);
				atp.speed *= 0.95;
				break;
			case ATP_NO_DET:
				log_msg(LOG_INFO, "atp->moving // base not found");
				msg_robot(MESSAGE_TYPE_BASE_NOT_FOUND, 0);
				new.state = MOVING;
				new.t_charge_done_base = 0;
				/* stop motor */
				if ((ret = do_motor(fd_uart, 0, 0, 0x0, 0x0)) < 0) {
					return ret;
				}
				if ((ret = uart_ir_enable(fd_uart, 0)) < 0) {
					return ret;
				}
				timeout = 1000;
				goto end;
				break;
			default:
				atp_ret = 0;
				log_msg(LOG_ERR, "unknown state");
				break;
		}

		ri = le = motor_to_pwm(50, atp.proximity, atp.speed, new.status.v_batt);
		
		switch(move) {
			case ATP_MOVE_FORWARD:
				
				left = right = 0;
				break;
			case ATP_MOVE_BACKWARD:
				if (new.status.leds == CODE_0X0X) {
					ri = motor_to_pwm(30, atp.proximity, atp.speed, new.status.v_batt);
					le = motor_to_pwm(95, atp.proximity, atp.speed, new.status.v_batt);
				} else if (new.status.leds == CODE_X0X0) {
					ri = motor_to_pwm(95, atp.proximity, atp.speed, new.status.v_batt);
					le = motor_to_pwm(30, atp.proximity, atp.speed, new.status.v_batt);
				} else {
					ri = le = motor_to_pwm(70, atp.proximity, atp.speed, new.status.v_batt);
				}
				/*
				if (new.status.leds & 0x6) {
					ri = le = motor_to_pwm(60, atp.proximity, atp.speed, new.status.v_batt);
				} else {
					ri = le = motor_to_pwm(90, atp.proximity, atp.speed, new.status.v_batt);
				}
				*/
				left = right = 1;
				break;
			case ATP_MOVE_RIGHT:
				ri = le = motor_to_pwm(45, atp.proximity, atp.speed, new.status.v_batt);
				left = 1;
				right = 0;
				break;
			case ATP_MOVE_LEFT:
				ri = le = motor_to_pwm(45, atp.proximity, atp.speed, new.status.v_batt);
				left = 0;
				right = 1;
				break;
			case ATP_MOVE_STILL:
				ri = le = 0x0;
				right = left = 0;
				break;
			default:
				ri = le = 0x0;
				right = left = 0;
				break;
		}
		
		log_msg(LOG_DEBUG, "atp state is: (%x,%x)", state.state, move);
		
		if ((ret = do_motor(fd_uart, left, right, le, ri)) < 0) {
			return ret;	
		}
		
		/* move motors */
		/* anyway we are limited by the serial communication speed */
		if (atp_ret) {
			timeout = atp_ret;
		} else {
			timeout = 1;	
		}		
		
		goto end;				
	}

	timeout = 1000;	

end:
	memcpy(&state, &new, sizeof(struct state));
	return timeout;
}

                                      
int main(int argc, char *argv[]) {
	int ret;
	int fd_uart = -1;
	int fd_sock = -1;
	fd_set fdsr;
	int opt;
	int do_daemon = 1;
	struct sockaddr_in server_address;
	struct timeval tv;
	int timeout = 0;
	struct state new;

	/* this will reset the C8051f33x on exit */
	/* no protection against segfault and such though */
	atexit(exit_function);
	signal(SIGINT, signal_quit);
	signal(SIGTERM, signal_quit);
	
    while ((opt = getopt(argc, argv, "d")) != -1) {
		switch (opt) {
			case 'd':
				do_daemon = 0;
				break;
			default:
				fprintf(stderr, "Usage: %s [-d]\n", argv[0]);
				exit(1);
				break;
		}
	}

	if (do_daemon) {
		if (daemon(0, 0)) {
			perror("Couldn't daemonize:");
		}
		log_init(LOG_SYSLG, "analog");
	} else {
		log_init(LOG_STDERR, "analog");
	}
	
	/* setjump for uart errors */
	if ((ret = setjmp(jmp_env))) {
		log_msg(LOG_ERR, "uart communication error:%x, resetting C8051F33x", ret);
		/* close previously opened file desciptor */
		close(fd_uart);
		close(fd_sock);
		c8051f33x_reset();
		if (state.state & ATP) {
			log_msg(LOG_ERR, "restarting atp after reset");
			restart_atp = 1;
		}
	}

	/* reset state */
	memset(&state, 0, sizeof(struct state)); 
	memset(&motor, 0, sizeof(struct motor));
	memset(&batt_alg, 0, sizeof(struct batt_alg));
			
	fd_uart = uart_open("/dev/ttyS1", UART_SPEED);

	if (fd_uart < 0) {
		return fd_uart;
	}
	state.fd_uart = fd_uart;

	/* setup sock udp */
	if ((fd_sock = socket(PF_INET, SOCK_DGRAM, 0)) == -1) {
		perror("udp socket");
		return 1;
	}

	server_address.sin_family = AF_INET;
	server_address.sin_addr.s_addr = INADDR_ANY;
	server_address.sin_port = htons(ENGINE_READ_PORT);

	if (bind(fd_sock, (struct sockaddr *) &server_address, sizeof(struct sockaddr_in)) == -1) {
		log_perror(LOG_ERR, "udp socket");
		goto error;
	}

	/* initiate battery */
	get_batt_alg();
	
	/* get initial state */	
	get_new_state(fd_uart, &new);
	memcpy(&state, &new, sizeof(struct state)); 	
	
	if (state.status.button && state.status.v_base > batt_alg.base_min) {
		gettimeofday(&tv, NULL);
		state.state = ON_BASE;
		msg_robot(MESSAGE_TYPE_DEACTIVATE, 0);
		if (new.status.v_batt < batt_alg.batt_min) {
			msg_robot(MESSAGE_TYPE_BATTERY_OFF, 0);
		}
		msg_leds("deactivate");
		if (charge_condition(&state, &tv)) {
			/* start charging */
			charge_start(fd_uart, &state);
		} 
	} else {
		msg_robot(MESSAGE_TYPE_CHARGE_OFF, 0);
		msg_robot(MESSAGE_TYPE_ACTIVATE, 0);
		msg_leds("activate");
		state.state = MOVING;
	}
	
	log_msg(LOG_NOTICE, "Initial state is: batt: %f, base: %f, button: %s, charge: %s, state:%d, temp: %f", state.status.v_batt, state.status.v_base, state.status.button?"on":"off", state.status.charge?"on":"off", state.state, state.status.temp); 
	
	tv.tv_sec = tv.tv_usec = 0;
	
	signal(SIGUSR1, signal_dump_status);

	if (restart_atp) {
		TEngineMsg msg = {0, 0};
		msg.Type = MESSAGE_TYPE_BASE_FIND;
		handle_user_msg(fd_uart, msg, NULL);
		/* should already be 0 */
		restart_atp = 0;
	}
	
	while (1) {
		int fd_max;
		struct timeval tv_now;
		FD_ZERO(&fdsr);
		FD_SET(fd_uart, &fdsr);
		FD_SET(fd_sock, &fdsr);
		
		fd_max = (fd_sock > fd_uart) ? fd_sock : fd_uart;

		gettimeofday(&tv_now, NULL);
		
		if (tv.tv_sec == 0 && tv.tv_usec == 0) {
			tv.tv_sec = timeout/1000;
			tv.tv_usec = (timeout % 1000)*1000;
		}

		ret = select(fd_max + 1, &fdsr, NULL, NULL, &tv);
				
		if (ret == -1) {
			if (errno == EINTR) {
				continue;
			}
			log_perror(LOG_ERR, "select");
			exit(1);
		}
		
		if (ret == 0) {			/* timeout */
			tv.tv_sec = tv.tv_usec = 0;
			ret = handle_event(fd_uart);
			if (ret > 0) {
				timeout = ret;
			} else if (ret < 0) {
				longjmp(jmp_env, ret);
			}
			continue;
		}

		/* async micro messages: only motor stop or button pressed at the moment */ 
		if (FD_ISSET(fd_uart, &fdsr)) {
			char byte;
			ret = read(fd_uart, &byte, 1);
			log_msg(LOG_DEBUG, "received async 0x%02x", byte);
			handle_uart_msg(fd_uart, byte);
		}

		/* message from robot */
		if (FD_ISSET(fd_sock, &fdsr)) {
			TEngineMsg msg;
			struct sockaddr_in from;
			socklen_t s_len = sizeof(struct sockaddr_in);

			if (recvfrom(fd_sock, (char *) &msg, sizeof(TEngineMsg), 0, (struct sockaddr *) &from, &s_len) == -1) {
				if (errno == EAGAIN || errno == EINTR) {
					continue;
				} else {
					log_perror(LOG_ERR, "udp read");
					goto error;
				}
			}

			log_msg(LOG_DEBUG, "received message (%x, %x)", msg.Type, msg.Value);

			if ((ret = handle_user_msg(fd_uart, msg, &from)) < 0) {
				log_msg(LOG_ERR, "error processing command");
			} else if (ret > 0) {
				timeout = ret;	
			}
		}
	}

  error:
	return 0;
}
