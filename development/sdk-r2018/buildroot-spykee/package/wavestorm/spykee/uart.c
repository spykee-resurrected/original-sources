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

/* $Id: uart.c 2010 2008-07-25 17:04:58Z bagland $ */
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

#include "uart.h"
#include "log.h"
#include "misc.h"

/* command to send */
static unsigned char cmd[3];
/* result from C8051F33x */
static unsigned char reply[REPLY_SIZE];
/* type of command currently sending */
static int type;
/* which byte in cmd are we at ? */
static int offset;
/* reply size -1 */
static int cmd_size[]= {
					[CMD_STATUS] = 4,
					[CMD_MOTEUR] = 2,
					[CMD_CHARGE] = 0,
					[CMD_IR] = 0,
					};

#define CMD_SIZE(_cmd) ((_cmd) < sizeof(cmd_size)?cmd_size[_cmd]:0)

/* if async_event & 0xFF00 != 0x0, we received async_event & 0xFF */
uint16_t async_event = 0;

/* process reply */
/* global reply is update */
int uart_complete(int fd_uart);
	
/* the fd of the correspond uart, errno is the case of error */
int uart_open(const char *tty_name, speed_t speed) {
	struct termios termios;
	int fd_uart;

	fd_uart = open(tty_name, O_RDWR);
	if (fd_uart == -1) {
		perror("Failed to open UART");
		return errno;
	}

	/* this prevent hard to find silly bugs */
	set_cloexec_flag(fd_uart, 1);
	
	/* Set up the terminal info */
	tcgetattr(fd_uart, &termios);
	cfmakeraw(&termios);

	/* Initalize to 9600 */
	cfsetispeed(&termios, speed);

	termios.c_iflag &= ~(IXON | IXOFF);
	termios.c_cflag &= ~(CRTSCTS);
	termios.c_cflag |= CLOCAL;
	termios.c_lflag &= ~(ICANON | ISIG);

	if (tcsetattr(fd_uart, TCSAFLUSH, &termios) == -1) {
		log_perror(LOG_ERR, "Failed to configure UART");
		return errno;
	}

	return fd_uart;
}

static int process_reply(int fd_uart, unsigned char byte) {
	if (offset == -1) {
		log_msg(LOG_ERR, "error processing reply, offset == -1");
		return PROCESS_ERROR;
	}
	if (type == CMD_MOTEUR) {	/* motor */
		reply[offset] = byte;
		if (byte == ACK) {
			if (offset == 2) {
				/* done */
				offset = -1;
				return PROCESS_DONE;
			} else {
				offset++;
				write(fd_uart, &cmd[offset], 1);
				return PROCESS_CONTINUE;
			}
		}
		async_event = 0xFF00 | (byte & 0xFF);
		log_msg(LOG_DEBUG, "async_event %x", byte);
		return PROCESS_CONTINUE; /* not ack, discard */
	} else if (type == CMD_STATUS) {	/* adc or status */
		if (offset == 0 && byte != ACK) { /* first byte should be ack */
			log_msg(LOG_DEBUG, "async_event %x", byte);
			async_event = 0xFF00 | (byte & 0xFF);
			return PROCESS_CONTINUE;
		}
		reply[offset] = byte;
		if (offset == 5) {
			type = 0;
			offset = -1;
			return PROCESS_DONE;
		} else {
			offset++;
			return PROCESS_CONTINUE;
		}
	} else if (type == CMD_CHARGE || type == CMD_IR) {
		reply[offset] = byte;
		if (byte == ACK) {
			/* done */
			offset = -1;
			return PROCESS_DONE;
		} else {
			log_msg(LOG_DEBUG, "async_event %x", byte);
			async_event = 0xFF00 | (byte & 0xFF);
		}
		return PROCESS_CONTINUE; /* not ack, discard */
	}

	return PROCESS_ERROR;
}


/* status must be allocated or null */ 
int uart_status(int fd_uart, struct uart_status *status) {
	int ret;
	
	log_msg(LOG_DEBUG, "sending status command");
	async_event = 0x0;
	cmd[0] = CMD_STATUS;
	cmd[1] = cmd[2] = 0;
	type = CMD_STATUS;
	offset = 0;
	memset(reply, 0x0, REPLY_SIZE);

	do {
		ret = write(fd_uart, cmd, 1);
	} while (ret == -1 && errno == EINTR);
	
	if (ret == -1) {
		return ret;
	}
	
	if ((ret = uart_complete(fd_uart)) < 0) {
		return ret;
	}
	
	log_msg(LOG_DEBUG, "status reply is %02x%02x%02x%02x%02x%02x", reply[0], reply[1], reply[2], reply[3], reply[4], reply[5]);
	
	if (status) {
		status->v_batt = ((reply[1] & 0x3) << 8) + (reply[2] & 0xFF);
		status->v_base = ((reply[1] & 0xC) << 6) + (reply[3] & 0xFF);
		status->temp = ((reply[1] & 0x30) << 4) + (reply[5] & 0xFF);
		status->v_batt = status->v_batt * 3.3 / 1024 * (8.25 + 2) / 2;
		status->v_base = status->v_base * 3.3 / 1024 * (8.25 + 2) / 2;
		status->temp = status->temp * 1.1268 - 271.3286; /* status->temp = (status->temp * 3.3/1024 - 0.776) / 0.00286; */
		status->button = !(reply[1] & 0x40);
		status->charge = !(reply[1] & 0x80);
		status->leds = !!(reply[4] & 0x08) << 0 |  !!(reply[4] & 0x02) << 1 | !!(reply[4] & 0x04) << 2 | !!(reply[4] & 0x01) << 3;
	}

	return  ret;
}

/* stop/start charge */
/* 0 => stop */
/* 1 => start */
int uart_charge(int fd_uart, int charge) {
	int ret;
	log_msg(LOG_DEBUG, "sending charge command, %s", charge ? "on" : "off");
	async_event = 0x0;
	cmd[0] = CMD_CHARGE | (!charge << 0x7);
	type = CMD_CHARGE;
	offset = 0;
	do {
		ret = write(fd_uart, cmd, 1);
	} while (ret == -1 && errno == EINTR);
	if (ret == -1) {
		return ret;
	}
	return uart_complete(fd_uart);
}

/* stop/start ir detection */
/* 0 => stop */
/* 1 => start */
int uart_ir_enable(int fd_uart, int enable) {
	int ret;
	log_msg(LOG_DEBUG, "sending ir enable command, %s", enable ? "on" : "off");

	async_event = 0x0;
	cmd[0] = CMD_IR | (!!enable << 7);
	offset = 0;
	type = CMD_IR;
	memset(reply, 0, REPLY_SIZE);
	do {
		ret = write(fd_uart, cmd, 1);
	} while (ret == -1 && errno == EINTR);
	if (ret == -1) {
		return ret;
	}
	return uart_complete(fd_uart);
}

/* val_l, val_r between 0x0 and 0xFF */
/* dir_l, dir_r 0 => forward, 1 => backward */
int uart_motor(int fd_uart, int dir_l, int dir_r, int val_l, int val_r) {
	int ret;
	log_msg(LOG_DEBUG, "sending moteur command, %d %x %d %x", dir_l, val_l, dir_r, val_r);
	async_event = 0x0;
	cmd[0] = CMD_MOTEUR;
	if (dir_l) {
		cmd[0] |= 0x80;
	}
	if (dir_r) {
		cmd[0] |= 0x40;
	}
	cmd[1] = 0xFF & val_l;
	cmd[2] = 0xFF & val_r;
	offset = 0;
	type = CMD_MOTEUR;
	memset(reply, 0, REPLY_SIZE);
	do {
		ret = write(fd_uart, cmd, 1);
	} while (ret == -1 && errno == EINTR);
	if (ret == -1) {
		return ret;
	}
	return uart_complete(fd_uart);
}

int uart_complete(int fd_uart) {
	int ret;
	fd_set fdsr;
	char rep;
	struct timeval tv_wait;

	while (1) {
		FD_ZERO(&fdsr);
		FD_SET(fd_uart, &fdsr);

		/* timeout */
		tv_wait.tv_sec = 1;
		tv_wait.tv_usec = 0;

		ret = select(fd_uart + 1, &fdsr, NULL, NULL, &tv_wait);

		if (ret == 0) {			/* timeout */
			return UART_TIMEOUT;
		} else if (ret == -1) {
			if (errno == EAGAIN || errno == EINTR) {
				continue;
			}
			return UART_ERROR;
		}

		ret = read(fd_uart, &rep, 1);
		if (ret == 0) {
			log_msg(LOG_ERR, "short read on uart ...");
			return UART_ERROR;
		} else if (ret == -1) {
			log_perror(LOG_ERR, "read on uart:");
			return UART_ERROR;
		}
		
		log_msg(LOG_DEBUG, "received sync 0x%02x", rep);

		ret = process_reply(fd_uart, rep);
		if (ret == PROCESS_CONTINUE) {
			continue;
		} else { /* (ret == PROCESS_ERROR || ret == PROCESS_DONE) */
			break;
		}
	}
	
	return ret;
}
