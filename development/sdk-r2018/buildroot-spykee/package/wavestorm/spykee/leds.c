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

/* $Id: leds.c 1841 2008-04-02 17:28:01Z bagland $ */


#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <errno.h>
#include <syslog.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <unistd.h>

#include "leds.h"
#include "log.h"
#include "misc.h"

#ifdef EMBEDDED
#include <asm/arch/gpio.h>
#endif


#ifdef EMBEDDED
#define Set_Led         _IOW('u',107,int)
static int fd_led;
static int led_state[4] = { 0, 0, 0, 0 };

void do_led(int led, int state) {
	struct gpio_ioctl_io g_io;
	struct gpio_ioctl_mode g_mode;
	
	if (state == 0x6 ) {
		g_mode.mode = GPIO_OUTPUT_MODE;
		g_mode.pin = led;
		g_mode.source = WL_GPIO_SEL_LED;
		ioctl(fd_led, GPIO_IOC_SMODE, &g_mode);
	} else {
		g_mode.mode = GPIO_OUTPUT_MODE;
		g_mode.pin = led;
		g_mode.source = WL_GPIO_SEL_GPIO;
		ioctl(fd_led, GPIO_IOC_SMODE, &g_mode);
		
		if (state & 0x1) {
			led_state[led] = !!(state & 0x2);
		} else {
			led_state[led] = 1 - led_state[led];
		}

		g_io.pin = led;
		g_io.state = led_state[led];
		ioctl(fd_led, GPIO_IOC_SIO, &g_io);
	}
}

int init_led(void) {
	struct gpio_ioctl_mode g_mode;

	fd_led = open("/dev/gpio", O_RDONLY);
	if (fd_led == -1) {
		log_perror(LOG_ERR, "can't open /dev/gpio");
		return errno;
	}
	
	set_cloexec_flag(fd_led, 1);

	g_mode.mode = GPIO_OUTPUT_MODE;
	g_mode.pin = 0;
	g_mode.source = WL_GPIO_SEL_GPIO;
	ioctl(fd_led, GPIO_IOC_SMODE, &g_mode);

	g_mode.mode = GPIO_OUTPUT_MODE;
	g_mode.pin = 1;
	g_mode.source = WL_GPIO_SEL_GPIO;
	ioctl(fd_led, GPIO_IOC_SMODE, &g_mode);

	g_mode.mode = GPIO_OUTPUT_MODE;
	g_mode.pin = 2;
	g_mode.source = WL_GPIO_SEL_GPIO;
	ioctl(fd_led, GPIO_IOC_SMODE, &g_mode);

	g_mode.mode = GPIO_OUTPUT_MODE;
	g_mode.pin = 3;
	g_mode.source = WL_GPIO_SEL_GPIO;
	ioctl(fd_led, GPIO_IOC_SMODE, &g_mode);

	do_led(0, 0x1);
	do_led(1, 0x1);
	do_led(2, 0x1);
	do_led(3, 0x1);

	return 0;
}

int open_led(void) {
	fd_led = open("/dev/gpio", O_RDONLY);
	if (fd_led == -1) {
		log_perror(LOG_ERR, "can't open /dev/gpio");
		return errno;
	} else {
		set_cloexec_flag(fd_led, 1);
		return fd_led;
	}
}

int test_leds(int argc, char *argv[]) {
	int led;
	int state;

	if (argc != 4) {
		goto usage;
	}

	if (is_integer(argv[2], 0, 4, &led)) {
		goto usage;
	}

	if (!strcmp(argv[3], "on")) {
		state = 0x3;
	} else if (!strcmp(argv[3], "off")) {
		state = 0x1;
	} else if (!strcmp(argv[3], "blink")) {
		state = 0x6;
	} else {
		goto usage;
	}
	
	if (led == 4) { /* camera led */
		if (state == 0x6) {
			fprintf(stderr, "Blinking not supported for camera led");	
		}
		fd_led = open("/dev/video0", O_RDWR);
		if (fd_led == -1) {
			log_perror(LOG_ERR, "opening /dev/video0");
			return -1;	
		}
		set_cloexec_flag(fd_led, 1);
		state = !!(state == 0x3);
		ioctl(fd_led, Set_Led, &state);
		return 0;
	}
	

	open_led();

	do_led(led, state);

	return 0;

  usage:
	fprintf(stderr, "Usage: %s leds [0|1|2|3] [on|off|blink]\n", argv[0]);
	return -1;
}


#else							/* EMBEDDED */

static int led_state[4] = { 0, 0, 0, 0 };

void do_led(int led, int state) {
	char buf[32];
	memset(buf, 0, sizeof(buf));
	
	if (state & 0x1) {
		led_state[led] = !!(state & 0x2);
	} else {
		led_state[led] = 1 - led_state[led];
	}
	
	if (led_state[led] == 0) {
		snprintf(buf, 32, "%d blank", led);
	} else {
		if (led < 2) {
			snprintf(buf, 32, "%d green", led);
		} else {
			snprintf(buf, 32, "%d red", led);
		}
	}
	

	{
		int fd_sock, ret;
		struct sockaddr_in to;
       
	   fd_sock = socket(PF_INET, SOCK_DGRAM, 0);
	   if (fd_sock == -1) {
	           log_perror(LOG_ERR, "socket bind to robot");
	           return;
	   }
	   
	   to.sin_family = AF_INET;
	   to.sin_port = htons(1234);
	   to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	          
	   ret = sendto(fd_sock, buf, sizeof(buf), 0, (struct sockaddr *) &to, sizeof(to));
	   close(fd_sock);
	}
}


int init_led(void) {
	return 0;
}

int open_led(void) {
	return -1;
}

int test_leds(int argc, char *argv[]) {
	return -1;
}
#endif
