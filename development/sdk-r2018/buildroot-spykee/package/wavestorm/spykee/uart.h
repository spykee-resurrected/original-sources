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

/* $Id: uart.h 2010 2008-07-25 17:04:58Z bagland $ */
#ifndef UART_H_
#define UART_H_

#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <termios.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <getopt.h>
#include <errno.h>
#include <inttypes.h>

struct uart_status {
	float v_batt;
	float v_base;
	float temp;
	char leds;
	char charge;
	char button;
};

extern int uart_open(const char *tty_name, speed_t speed);

/* val_l, val_r between 0x0 and 0xFF */
/* dir_l, dir_r 0 => forward, 1 => backward */
extern int uart_motor(int fd_uart, int dir_l, int dir_r, int val_l, int val_r);
/* stop/start charge */
/* 0 => stop */
/* 1 => start */
extern int uart_charge(int fd_uart, int charge);
/* stop/start charge */
/* 0 => stop */
/* 1 => start */
extern int uart_ir_enable(int fd_uart, int enable);
extern int uart_status(int fd_uart, struct uart_status *status);

/* if async_event & 0xFF00 != 0x0, we received async_event & 0xFF */
/* ugly kludge */
extern uint16_t async_event;


#define ACK            0x80
#define BUTTON_PRESSED 0x01

#define CMD_MOTEUR     0x01
#define CMD_STATUS     0x02
#define CMD_CHARGE     0x03
#define CMD_IR         0x04
#define CMD_PWM_STATUS 0x05

#define REPLY_SIZE 7


#define UART_ERROR   -1
#define UART_TIMEOUT -2

#define PROCESS_CONTINUE 1
#define PROCESS_ERROR    -1
#define PROCESS_DONE     0

#define UART_SPEED B38400



#endif							/* UART_H_ */
