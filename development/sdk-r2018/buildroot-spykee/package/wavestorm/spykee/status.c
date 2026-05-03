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

/* $Id: status.c 2010 2008-07-25 17:04:58Z bagland $ */

#include <sys/time.h>

#include "cmds.h"
#include "log.h"
#include "misc.h"
#include "uart.h"

int status(int argc, char *argv[]) {
	int fd_uart;
	int ret;
	struct uart_status status;
	struct timeval tv1, tv2;

	if (argc != 2) {
		goto usage;
	}

	fd_uart = uart_open("/dev/ttyS1", UART_SPEED);
	if (fd_uart < 0) {
		log_perror(LOG_ERR, "couldn't open UART");
		return fd_uart;
	}

	gettimeofday(&tv1, NULL);
	if ((ret = uart_status(fd_uart, &status) < 0)) {
		log_perror(LOG_ERR, "couldn't write to UART");
		goto exit;
	}
	gettimeofday(&tv2, NULL);
	fprintf(stdout, "status:\nbatt: %f\nbase: %f\ntemp: %f\nleds: %x\ncharge: %s\nbutton: %s\n", status.v_batt, status.v_base, status.temp, status.leds, status.charge?"on":"off", status.button?"on":"off");
	
  exit:
	close(fd_uart);
	return ret;

  usage:
	fprintf(stderr, "Usage: %s status\n", argv[0]);
	return -1;
}
