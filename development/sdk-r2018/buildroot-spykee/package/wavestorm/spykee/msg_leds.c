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

/* $Id: msg_leds.c 1825 2008-03-24 15:14:10Z bagland $ */
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <syslog.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <errno.h>
#include <netinet/in.h>
#include <string.h>
#include <arpa/inet.h>


#include "log.h"
#include "ledsd.h"

int main(int argc, const char *argv[]) {
	int sock;
	struct sockaddr_in sockaddr_to;

	if (argc != 2) {
		fprintf(stderr, "Usage: %s message\n", argv[0]);
		return 1;
	}

	/* setup socket */
	if ((sock = socket(PF_INET, SOCK_DGRAM, 0)) == -1) {
		perror("socket");
		return 1;
	}

	sockaddr_to.sin_family = AF_INET;
	sockaddr_to.sin_port = htons(LEDSD_PORT);
	sockaddr_to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	
	/* non blocking socket */
	fcntl(sock, F_SETFL, O_NONBLOCK);

	sendto(sock, argv[1], strlen(argv[1]), O_NONBLOCK, (struct sockaddr *) &sockaddr_to, sizeof(struct sockaddr_in));

	return 0;
}
