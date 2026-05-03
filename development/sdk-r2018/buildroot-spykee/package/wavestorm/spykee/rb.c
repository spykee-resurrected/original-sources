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

/* $Id: rb.c 1973 2008-05-28 13:13:07Z bagland $ */
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/time.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <arpa/inet.h>
#include <sys/reboot.h>
#include <fcntl.h>
#include <errno.h>

#include "log.h"
#include "cfg.h"
#include "misc.h"
#include "uart.h"
#include "Engine.h"
#include "Robot.h"
#include "misc_robot.h"

/* return 1 if charging_button is pressed, 0 else */
static int charging_button(void) {
	struct uart_status status;
	msg_send(MSG_STATUS, 0, DEST_ANALOG, &status, sizeof(status));
	
	return status.button;
}
	

/* unused sig arg for signal handler */
static void switch_network(int sig) {
	char *np_s, *nid_s, *wifi_mode_s;
	int np, nid, wifi_mode;
	
	np_s = cfg_get("network_pref");
	nid_s = cfg_get("network_id");
	wifi_mode_s = cfg_get("wifi_mode");
	
	if (np_s == NULL || is_integer(np_s, 0, 0, &np)) {
		np = -1;	
	}
	if (nid_s == NULL || is_integer(nid_s, 0, 0, &nid)) {
		nid = -1;	
	}
	if (wifi_mode_s == NULL || is_integer(wifi_mode_s, 0, 0, &wifi_mode)) {
		wifi_mode = -1;	
	}
	
	if (nid == -1 || wifi_mode == -1 || np == -1) {
		/* something is wrong, relaunch wifi */
		log_msg(LOG_ERR, "problem with configuration");
		cfg_set("network_pref", "0");
	} else if (wifi_mode) { /* adhoc mode, restart */
		log_msg(LOG_NOTICE, "adhoc mode,restart from the first ssid");
		cfg_set("network_pref", "0");	
	} else {
		char pref[5];
		log_msg(LOG_NOTICE, "switching to next ssid");
		snprintf(pref, 4, "%d", ((nid>np)?nid:np)+1);
		cfg_set("network_pref", pref);
	}
	
	cfg_set("wifi_grab", "0");
	cfg_rm("wifi_last_ssid");
	/* kill robot, since it's going to be blocking on the tcp connection */
	system("killall robot");
	system("/etc/rc.d/wifi.sh");
	/* relaunch it now */
	system("robot -l /dev/null -L /dev/null");
}
                                      
 int main(int argc, char *argv[]) {
	int ret;
	fd_set fdsr;
	int fd_rb;
	int opt;
	int do_daemon = 1;
	struct timeval tv;
	char c = 0;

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
		log_init(LOG_SYSLG, "rb");
	} else {
		log_init(LOG_STDERR, "rb");
	}
	
	signal(SIGUSR2, switch_network);
	
	fd_rb = open("/dev/rb", O_RDONLY);
	if (fd_rb < 0) {
		log_perror(LOG_ERR, "opening /dev/rb");
	}
	set_cloexec_flag(fd_rb, 1);
	
	if (read(fd_rb, &c, 1) == -1) {
		log_perror(LOG_ERR, "reading /dev/rb");
		exit(1);
	}
	
	while (1) {
		FD_ZERO(&fdsr);
		FD_SET(fd_rb, &fdsr);
				
		if (c == 0) {
			/* timeout for button release */
			tv.tv_sec = 10;
			tv.tv_usec = 0;
			ret = select(fd_rb + 1, &fdsr, NULL, NULL, &tv);
		} else {
			ret = select(fd_rb + 1, &fdsr, NULL, NULL, NULL);
		}
		
		if (ret == -1) {
			if (errno == EINTR) {
				continue;
			}
			log_perror(LOG_ERR, "select on /dev/rb");
			exit(1);	
		}
		
		if (ret == 0 && c == 0) { /* button pressed more than 10s, resetting ...*/
			int fd_console;
			fd_console = open("/dev/console", O_WRONLY);
			if (fd_console != -1) {
				write(fd_console, "push button reset\r\n", 19);
				fsync(fd_console);
				close(fd_console);
			}
			log_msg(LOG_INFO, "resetting due to button action");
			cfg_default();
			system("robot_status PLAY_SOUND 20");
			sleep(1);
			reboot(RB_AUTOBOOT);
			exit(0);
		}
		
		if (ret != 0 && c == 0) { 
			log_msg(LOG_INFO, "short button press");
			system("robot_status PLAY_SOUND 17");
			if (charging_button()) {
				system("self_test");
			} else {
				/* to allow the sound to be played before killing robot */
				sleep(2);
				switch_network(0);
			}
		}
		
		if (read(fd_rb, &c, 1) == -1) {
			log_perror(LOG_ERR, "reading /dev/rb");
			exit(1);	
		}
		
	}
  
	return 0;
}
