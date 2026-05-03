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
#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/types.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>

#include "log.h"
#include "misc.h"
#include "Engine.h"
#include "Robot.h"

static unsigned int motor_left = ((50 & 0xFFFF) << 16) | (-50 & 0xFFFF);
static unsigned int motor_right = ((-50 & 0xFFFF) << 16) | (50 & 0xFFFF);

static int msg_analog(char type, int value) {
       TEngineMsg msg;
       int fd_sock, ret;
       struct sockaddr_in to;
       
       msg.Type = type;
       msg.Value = value;
       
       fd_sock = socket(PF_INET, SOCK_DGRAM, 0);
       if (fd_sock == -1) {
               log_perror(LOG_ERR, "socket bind to robot");
               return errno;
       }
       
       to.sin_family = AF_INET;
       to.sin_port = htons(ENGINE_READ_PORT);
       to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
              
       ret = sendto(fd_sock, (void *) &msg, sizeof(msg), 0, (struct sockaddr *) &to, sizeof(to));
       close(fd_sock);
       return ret; 
}

int main(int argc, char *argv[]) {
	int ret;
	int opt;
	int fd_sock;
	int do_daemon = 1;
	struct sockaddr_in server_address;
	int activate = 0;
	struct timeval tv;
	int direction = 0;
	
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
		log_init(LOG_SYSLG, "safety");
	} else {
		log_init(LOG_STDERR, "safety");
	}
	
	fd_sock = socket(AF_INET, SOCK_DGRAM, 0);
	if (fd_sock < 0) {
		log_perror(LOG_ERR, "socket");
		exit(1);
	}
	
	server_address.sin_family = AF_INET;
	server_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	server_address.sin_port = htons(ENGINE_WRITE_PORT);
	
	if (bind(fd_sock, (struct sockaddr *) &server_address, sizeof(struct sockaddr_in)) < 0) {
		log_perror(LOG_ERR, "bind");
		exit(1);
	}

	/* ask for update */
	msg_analog(MESSAGE_TYPE_UPDATE, 0);
	
	while (1) {
		fd_set fdsr;
		
		FD_ZERO(&fdsr);
		FD_SET(fd_sock, &fdsr);
		
		if (activate) {
			ret = select(fd_sock + 1, &fdsr, NULL, NULL, &tv);
		} else {
			ret = select(fd_sock + 1, &fdsr, NULL, NULL, NULL);
		}
		
		if (ret < 0 && errno == EINTR) {
			continue;
		}
		
		if (ret < 0) {
			log_perror(LOG_ERR, "select");
			exit(1);
		}
		
		if (ret == 0) {
			/* timeout */
			tv.tv_sec = 2;
			tv.tv_usec = 0;
			if (direction) {
				msg_analog(MESSAGE_TYPE_MOVE, motor_left);
			} else {
				msg_analog(MESSAGE_TYPE_MOVE, motor_right);
			}
			direction = 1 - direction;
			continue;
		}
		
		if (FD_ISSET(fd_sock, &fdsr)) {
			TEngineMsg msg;
			ret = read(fd_sock, (void *) &msg, sizeof(msg));
			if (ret < 0) {
				log_perror(LOG_ERR, "udp read");
				exit(1);
			}
			if (ret != sizeof(msg)) {
				log_msg(LOG_INFO, "wrong udp message size");
				continue;
			}
			log_msg(LOG_DEBUG, "received message: (%d, %d)", msg.Type, msg.Value);
			switch(msg.Type) {
				case MESSAGE_TYPE_ACTIVATE:
					log_msg(LOG_NOTICE, "activating");
					/* reset timeout */
					tv.tv_sec = 2;
					tv.tv_usec = 0;
					activate = 1;
					break;
				case MESSAGE_TYPE_DEACTIVATE:
					log_msg(LOG_NOTICE, "deactivating");
					msg_analog(MESSAGE_TYPE_MOVE, 0);
					activate = 0;
					break;
				default:
					break;
			}
		}
		
	}
	
	return 0;
}
