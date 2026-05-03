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

/* $Id: cerberus.c 1883 2008-04-25 06:13:16Z bagland $ */
#include <sys/types.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "log.h"
#include "Engine.h"
#include "Robot.h"
#include "misc.h"

#define TIMEOUT 15 /* seconds */

void restart_robot(void) {
	system("robot_status BASE_FIND_CANCEL");
	system("killall -9 robot");
	sleep(1);
	system("robot -L /dev/null -l /dev/null");
}

void restart_analog(void) {
	system("robot_status BASE_NOT_FOUND");
	system("killall -9 analog");
	sleep(1);
	system("analog");
}

int main(int argc, char *argv[]) {
	int ret;
	int opt;
	int do_daemon = 1;
	int sock;
	struct sockaddr_in to;
	TEngineMsg msg;
	int timeout = TIMEOUT;
		
	
    while ((opt = getopt(argc, argv, "dt:")) != -1) {
		switch (opt) {
			case 'd':
				do_daemon = 0;
				break;
			case 't':
				is_integer(optarg, 0, 0, &timeout);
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
		log_init(LOG_SYSLG, "cerberus");
	} else {
		log_init(LOG_STDERR, "cerberus");
	}
	
	log_msg(LOG_NOTICE, "starting watchdog daemon");
	
	if ((sock = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
		log_perror(LOG_ERR, "open socket");
		return 0;
	}
	
	if (set_nonblock_flag(sock, 1) < 0) {
		log_perror(LOG_ERR, "fcntl o_nonblock");
	}

	
	to.sin_family = AF_INET;
	to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		
	while(1) {
		struct timeval tv;
		fd_set fdrs;
						
		sleep(5);
		to.sin_port = htons(ENGINE_READ_PORT);
		msg.Type = MESSAGE_TYPE_WATCHDOG;
		msg.Value = 0;
		if (sendto(sock, &msg, sizeof(TEngineMsg), 0, (struct sockaddr *) &to, sizeof(struct sockaddr_in)) < 0) {
			if (errno == EAGAIN || errno == EINTR) {
				continue;
			}
			log_perror(LOG_ERR, "write");
			return 0;
		}
		
		tv.tv_sec = timeout;
		tv.tv_usec = 0;
		FD_ZERO(&fdrs);
		FD_SET(sock, &fdrs);
					
		ret = select(sock + 1, &fdrs, NULL, NULL, &tv);
		
		if (ret < 0) {
			if (errno == EINTR)
				continue;
			log_perror(LOG_ERR, "select");
			return 0;
		}
		
		if (ret == 0) {
			log_msg(LOG_NOTICE, "timeout from analog");
			restart_analog();
			continue;
		}
		
		if (FD_ISSET(sock, &fdrs) && read(sock, &msg, sizeof(TEngineMsg)) < 0) {
			if (errno == ECONNREFUSED || errno == EPIPE) {
				log_msg(LOG_NOTICE, "conn refused from analog");
				restart_analog();
				continue;
			}
			if (errno == EINTR || errno == EAGAIN) {
				continue;
			}
			log_perror(LOG_ERR, "read");
			return 0;
		}
		
		to.sin_port = htons(ENGINE_WRITE_PORT);
		msg.Type = MESSAGE_TYPE_WATCHDOG;
		msg.Value = 0;
		if (sendto(sock, &msg, sizeof(TEngineMsg), 0, (struct sockaddr *) &to, sizeof(struct sockaddr_in)) < 0) {
			if (errno == EAGAIN || errno == EINTR) {
				continue;
			}
			log_perror(LOG_ERR, "write");
			return 0;
		}
		
		tv.tv_sec = timeout;
		tv.tv_usec = 0;
		FD_ZERO(&fdrs);
		FD_SET(sock, &fdrs);
					
		ret = select(sock + 1, &fdrs, NULL, NULL, &tv);
		
		if (ret < 0) {
			if (errno == EINTR)
				continue;
			log_perror(LOG_ERR, "select");
			return 0;
		}
		
		if (ret == 0) {
			log_msg(LOG_NOTICE, "timeout from robot");
			restart_robot();
			continue;
		}
		
		if (FD_ISSET(sock, &fdrs) && read(sock, &msg, sizeof(TEngineMsg)) < 0) {
			if (errno == ECONNREFUSED || errno == EPIPE) {
				log_msg(LOG_NOTICE, "conn refused from robot");
				restart_robot();
				continue;
			}
			if (errno == EAGAIN || errno == EINTR) {
				continue;
			}
			log_perror(LOG_ERR, "read");
			return 0;
		}
	}
}
