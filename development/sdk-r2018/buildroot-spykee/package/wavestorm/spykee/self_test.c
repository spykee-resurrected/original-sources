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

/* $Id: self_test.c 1875 2008-04-23 07:22:47Z bagland $ */

#include <syslog.h>
#include <sys/select.h>
#include <unistd.h>
#include <sys/types.h>
#include <linux/soundcard.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <sys/stat.h>

#include "uart.h"
#include "leds.h"
#include "log.h"
#include "cfg.h"
#include "cmds.h"
#include "misc.h"

#define press_button(coin) do { if (button_pressed(fd_uart)) goto err; } while (0)

#define DEVICE_MIC     "/dev/dsp1"
#define DEVICE_SPEAKER "/dev/dsp"

/* trap SIGTERM, SIGINT to trigger atexit registered function */
static void signal_quit(int sig) {
	exit(0);
}

void sig_handler(int i) {
	return;
}

static void reset_c8051f33x(void);

static void get_status(int fd_uart, struct uart_status *status) {
	int ret;
	
	do {
		ret = uart_status(fd_uart, status);
		if (ret < 0) {
			reset_c8051f33x();
			usleep(50000);
		} else {
			break;
		}
	} while (1);
}

static void leds_red(void) {
	do_led(0, LED_OFF);
	do_led(1, LED_OFF);
	do_led(2, LED_ON);
	do_led(3, LED_ON);
}

static void leds_green(void) {
	do_led(0, LED_ON);
	do_led(1, LED_ON);
	do_led(2, LED_OFF);
	do_led(3, LED_OFF);
}

static void leds_off(void) {
	do_led(0, LED_OFF);
	do_led(1, LED_OFF);
	do_led(2, LED_OFF);
	do_led(3, LED_OFF);
}

static int button_pressed(int fd_uart) {
	int ret;
	fd_set fds_r;
	struct timeval tv;
	char buf[256];
	struct uart_status status;
	
	usleep(500000);
	/* purge buffer */
	do {
		tv.tv_sec = 0;
		tv.tv_usec = 1;
		
		FD_ZERO(&fds_r);
		FD_SET(fd_uart, &fds_r);
			
		ret = select (fd_uart+1, &fds_r, NULL, NULL, &tv);
		if (ret == 0) {
			break;
		} else if (ret < 0) {
			if (errno == EAGAIN || errno == EINTR)
				continue;
			else
				return -1;
		} else {
			read(fd_uart, buf, 256);
			break;
		}
		
	} while (1);
	
	/*do {
		ret = read(fd_uart, &c, 1);
	} while(ret != 1 || ((c & BUTTON_PRESSED) && (c & 0x40)));*/
	
	
	do {
		get_status(fd_uart, &status);
		if (status.button)
			return
		usleep(10000);
	} while(1);
	
	if (ret != 1) {
		return -1;
	}
	
	return 0;
}

static void leds_blink(void) {
	do_led(0, LED_BLINK);
	do_led(1, LED_BLINK);
	do_led(2, LED_BLINK);
	do_led(3, LED_BLINK);
}


static void reset_c8051f33x(void) {
	system("echo 1 > /sys/class/c2port/c2port0/access"); 
	system("echo 1 > /sys/class/c2port/c2port0/reset"); 
	system("echo 0 > /sys/class/c2port/c2port0/access"); 
}

int main(int argc, char *argv[]) {
	int fd_uart;
	struct uart_status status;
	int opt;
	int do_daemon = 0;
	char *wifi_mode;
	int fd_speaker = -1;
	
	
	/* this will reset the C8051f33x on exit */
	/* no protection against segfault and such though */
	atexit(reset_c8051f33x);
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
    system("killall robot 2>/dev/null");
    system("killall analog 2>/dev/null");

	if (do_daemon) {
		if (daemon(0, 0)) {
			perror("Couldn't daemonize:");
		}
		log_init(LOG_SYSLG, "self_test");
	} else {
		log_init(LOG_STDERR, "self_test");
	}
	
	init_led();

	/* blink all leds */
	leds_blink();
	sleep(1);
	leds_off();
	
	fd_uart = uart_open("/dev/ttyS1", UART_SPEED);
	if (fd_uart < 0) {
		/* fix me, make led red for failure */
		goto err;
	}
	
	log_msg(LOG_NOTICE, "leds test");
	
	/* blink all leds */
	leds_blink();
	sleep(1);
	leds_off();
	
	/* switch on the four LEDs in succession */
	press_button();
	do_led(0, LED_ON);	
	press_button();
	do_led(0, LED_OFF);
	do_led(1, LED_ON);
	press_button();
	do_led(1, LED_OFF);
	do_led(2, LED_ON);
	press_button();
	do_led(2, LED_OFF);
	do_led(3, LED_ON);
	press_button();
	do_led(3, LED_OFF);

	/* move motors */
	log_msg(LOG_NOTICE, "motor test");
	uart_motor(fd_uart, 0, 0, 0x30, 0x30);
	press_button();
	uart_motor(fd_uart, 1, 1, 0x30, 0x30);
	press_button();
	uart_motor(fd_uart, 0, 0, 0x0, 0x30);
	press_button();
	uart_motor(fd_uart, 0, 1, 0x0, 0x30);
	press_button();
	uart_motor(fd_uart, 0, 0, 0x30, 0x0);
	press_button();
	uart_motor(fd_uart, 1, 0, 0x30, 0x0);
	press_button();
	uart_motor(fd_uart, 0, 0, 0x0, 0x0);
	
	/* ir leds */
	log_msg(LOG_NOTICE, "ir leds");
	leds_off();
	press_button();
	uart_ir_enable(fd_uart, 1);
	while (1) {
		sleep(1);
		get_status(fd_uart, &status);
		do_led(0, 0x1 | !!(status.leds & 0x1) << 1);
		do_led(1, 0x1 | !!(status.leds & 0x2) << 1);
		do_led(2, 0x1 | !!(status.leds & 0x4) << 1);
		do_led(3, 0x1 | !!(status.leds & 0x8) << 1);
		log_msg(LOG_DEBUG, "%x", status.leds);
		if (status.button)
			break;
		
	}
	
	leds_blink();
	sleep(1);
	leds_off();

	/* speaker */
	log_msg(LOG_NOTICE, "speaker");
	system("audio_mixer set-volume -c all -v 65");
	fd_speaker = open(DEVICE_SPEAKER, O_WRONLY);
	if(fd_speaker == -1) {
		log_perror(LOG_ERR, "opening " DEVICE_SPEAKER);
		goto err;
	}
	set_cloexec_flag(fd_speaker, 1);
	play_freq(fd_speaker, 300, 3);
	press_button();
	play_freq(fd_speaker, 1500, 3);
	press_button();
	play_freq(fd_speaker, 5000, 3);
	press_button();
	
	leds_blink();
	sleep(1);
	leds_off();
	
	log_msg(LOG_NOTICE, "connecting to spykee_prod_test");
	signal(SIGHUP, &sig_handler);
	cfg_set("wireless-fav", "infra:spykee_prod_test:::");
	cfg_set("network_id", "0");
	cfg_set("network_pref", "0");
	cfg_set("wifi_mode", "-1");
	system("/etc/init.d/S40wifi 2>/dev/null 1>/dev/null");
	sleep(30);
	wifi_mode = cfg_get("wifi_mode");
	if (wifi_mode != NULL && !strncmp(wifi_mode, "0", 2)) {
		log_msg(LOG_NOTICE, "connected");
		leds_green();
		system("spykee_prod_test -B -u $(cfg get uid) &");
	} else {
		log_msg(LOG_NOTICE, "connection failed");
		leds_red();
	}
	
	
	cfg_set("test_mode", "1");
	cfg_commit();
	
	leds_green();
	
	return 0;

err:
	/* light red leds */
	leds_red();
	close(fd_speaker);

	return 1;
}
