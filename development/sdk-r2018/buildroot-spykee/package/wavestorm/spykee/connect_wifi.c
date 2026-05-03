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

/* $Id: connect_wifi.c 1879 2008-04-24 11:33:35Z bagland $ */
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>

#include "cmds.h"
#include "misc.h"

void sig_handler(int i) {
	return;
}

int connect_wifi(int argc, char *argv[]) {
	int timeout;
	char buf[256];
	
	if (argc != 4) {
		goto usage;
	}
	  
	if (is_integer(argv[3], 0, 0, &timeout)) {
		goto usage;
	}
	signal(SIGHUP, &sig_handler);
	 
	snprintf(buf, 255, "cfg set wireless-fav infra:\"%s\":::", argv[2]);
	system(buf);
	system("cfg set network_id 0");
	system("cfg set network_pref 0");
	system("/etc/init.d/S40wifi 2>/dev/null 1>/dev/null");
	
	sleep(timeout);
	
	system("[ \"$(cat /tmp/wifi_state)\" == \"CONNECTED\" -a \"$(cfg get wifi_mode)\" == \"0\" ] && echo \"connected\" || echo \"timeout\"");
	
	return 0;
	
 usage:
  	fprintf(stderr, "%s connect [ssid] [timeout]\n", argv[0]);
  	return -1;
}
