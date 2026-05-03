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

#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <inttypes.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#include "misc_robot.h"
#include "Engine.h"
#include "uart.h"
#include "log.h"
#include "Robot.h"

inline int msg_robot(uint8_t type, uint32_t value) {
	return msg_send(type, value, DEST_ROBOT, NULL, 0); 
}

inline int msg_analog(uint8_t type, uint32_t value) {
	return msg_send(type, value, DEST_ANALOG, NULL, 0);
}

int msg_send(uint8_t type, uint32_t value, int dest, void *data, int data_len) {
	int fd_sock, ret;
	struct sockaddr_in to;
	TEngineMsg msg;
	
	msg.Value = value;
	msg.Type = type;

	fd_sock = socket(PF_INET, SOCK_DGRAM, 0);
	if (fd_sock == -1) {
		log_perror(LOG_ERR, "socket bind to robot");
		return errno;
	}
	
	to.sin_family = AF_INET;
	if (dest == DEST_ROBOT) {
		to.sin_port = htons(ENGINE_WRITE_PORT);
	} else {
		to.sin_port = htons(ENGINE_READ_PORT);
	}

	to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	
    while(((ret = sendto(fd_sock, (void *) &msg, sizeof(msg), 0, (struct sockaddr *) &to, sizeof(to))) == -1) && (errno == EINTR));
    if (ret == -1) {
    	log_perror(LOG_ERR, "sendto msg_send");
    	goto err;
    }
    ret = 0;
    
    /* check for reply */
	if (data != NULL) {
		if ((ret = read(fd_sock, data, data_len)) != data_len) {
			goto err;
		}
		ret = 0;
	}

err:
	close(fd_sock);
	return ret;
}
