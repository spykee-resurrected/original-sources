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

/* $Id: motor2.c 1982 2008-06-10 09:47:17Z bagland $ */

#include "cmds.h"
#include "log.h"
#include "misc.h"
#include "uart.h"

int motor2(int argc, char *argv[]) {
	int left, right;
	int dir_l, dir_r;
	int fd_uart;
	int ret;
	struct uart_status status; 

	if (argc != 6) {
		goto usage;
	}

	if (is_integer(argv[3], -255, 255, &left)) {
		goto usage;
	}

	if (is_integer(argv[5], -255, 255, &right)) {
		goto usage;
	}

	fd_uart = uart_open("/dev/ttyS1", UART_SPEED);
	if (fd_uart < 0) {
		log_perror(LOG_ERR, "couldn't open UART");
		return fd_uart;
	}

	
	if ((ret = uart_status(fd_uart, &status)) < 0) {
		log_perror(LOG_ERR, "couldn't get status");
		return ret;
	}
	
	left =  left * 10.0/((float) status.v_batt); 
	right = right * 10.0/((float) status.v_batt);
	fprintf(stdout, "%d, %d\n", left, right);

	dir_l = (left >= 0) ? 0 : 1;
	dir_r = (right >= 0) ? 0 : 1;
	left = left ? (0xFF - abs(left)) : 0;
	right = right ? (0xFF - abs(right)) : 0;
	if ((ret = uart_motor(fd_uart, dir_l, dir_r, left, right)) < 0) {
		log_perror(LOG_ERR, "couldn't write to UART");
	}


	close(fd_uart);
	return ret;

  usage:
	fprintf(stderr, "Usage: %s motor left [-255|255] right [-255|255]\n", argv[0]);
	return -1;
}
