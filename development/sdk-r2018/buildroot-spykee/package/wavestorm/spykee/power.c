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

/* $Id: power.c 1879 2008-04-24 11:33:35Z bagland $ */
#include "cmds.h"
#include "uart.h"
#include "log.h"


int power(int argc, char *argv[]) {
	int fd_uart;
	int ret;
	struct uart_status status;
	int show_batt = 0, show_base = 0;
	
	if (argc != 3) {
		goto usage;	
	}
	
	if (!strcmp(argv[2], "batt")) {
		show_batt = 1;
	} else if (!strcmp(argv[2], "base")) {
		show_base = 1;
	} else {
		goto usage;
	}

	fd_uart = uart_open("/dev/ttyS1", UART_SPEED);
	if (fd_uart < 0) {
		log_perror(LOG_ERR, "couldn't open UART");
		return fd_uart;
	}

	if ((ret = uart_status(fd_uart, &status)) < 0) {
		log_perror(LOG_ERR, "couldn't write to UART");
		goto exit;
	}
	
	ret = 0;
			
	if (show_batt) {
		printf("J4 Battery voltage: %f\n", status.v_batt);
	} else {
		printf("J15 Base voltage: %f\n", status.v_base);
	}

  exit:
	close(fd_uart);
	return ret;
  usage:
  	fprintf(stderr, "%s power [batt|base]\n", argv[0]);
  	return -1;
}
