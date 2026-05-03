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

/* $Id: display_ir_leds.c 1825 2008-03-24 15:14:10Z bagland $ */

#include <syslog.h>
#include <sys/select.h>
#include <unistd.h>
#include <sys/types.h>
#include <linux/soundcard.h>
#include <sys/ioctl.h>


#include "uart.h"
#include "leds.h"
#include "log.h"
#include "cfg.h"
#include "cmds.h"

/* trap SIGTERM, SIGINT to trigger atexit registered function */
static void signal_quit(int sig) {
	exit(0);
}

void sig_handler(int i) {
	return;
}

static void leds_off(void) {
	do_led(0, LED_OFF);
	do_led(1, LED_OFF);
	do_led(2, LED_OFF);
	do_led(3, LED_OFF);
}

static void leds_red(void) {
	do_led(0, LED_OFF);
	do_led(1, LED_OFF);
	do_led(2, LED_ON);
	do_led(3, LED_ON);
}


static void exit_function(void) {
	system("echo 1 > /sys/class/c2port/c2port0/access"); 
	system("echo 1 > /sys/class/c2port/c2port0/reset"); 
	system("echo 0 > /sys/class/c2port/c2port0/access"); 
}

int main(int argc, char *argv[]) {
	int fd_uart;
	struct uart_status status;
	int opt;
	int do_daemon = 0;
	
	/* this will reset the C8051f33x on exit */
	/* no protection against segfault and such though */
	atexit(exit_function);
	signal(SIGINT, signal_quit);
	signal(SIGTERM, signal_quit);
	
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
	
	system("killall cerberus 2>/dev/null");
    system("killall ledsd 2>/dev/null");
    system("killall self_test 2>/dev/null");
    system("killall robot 2>/dev/null");
    system("killall analog 2>/dev/null");

	if (do_daemon) {
		if (daemon(0, 0)) {
			perror("Couldn't daemonize:");
		}
		log_init(LOG_SYSLG, "display_ir_leds");
	} else {
		log_init(LOG_STDERR, "display_ir_leds");
	}
	
	init_led();
	leds_off();
	
	fd_uart = uart_open("/dev/ttyS1", UART_SPEED);
	if (fd_uart < 0) {
		/* fix me, make led red for failure */
		goto err;
	}

	/* ir leds */
	log_msg(LOG_NOTICE, "ir leds");
	uart_ir_enable(fd_uart, 1);
	while (1) {
		uart_status(fd_uart, &status);
		sleep(1);
		do_led(0, 0x1 | !!(status.leds & 0x1) << 1);
		do_led(3, 0x1 | !!(status.leds & 0x2) << 1);
		do_led(2, 0x1 | !!(status.leds & 0x4) << 1);
		do_led(1, 0x1 | !!(status.leds & 0x8) << 1);
		log_msg(LOG_DEBUG, "%x", status.leds);
	}

	
	leds_off();
	return 0;
	
err:
	/* light red leds */
	leds_red();

	return 1;
}
