/* Copyright WaveStorm SAS, 2007
   Target: C8051F30x
   $Id: main.c 2011 2008-07-25 17:08:02Z bagland $ */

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


#include "C8051F330.h"
#include "init.h"

unsigned char data adc[4] = {0, 0, 0};
unsigned char data cmd[3] = { 0, 0, 0};
unsigned char data send[6] = { 0, 0, 0, 0, 0, 0};
unsigned char data offset = 0;
unsigned char data motor_left = 0;
unsigned char data motor_right = 0;
unsigned char data send_offset = 0;

int bdata micro_status = 0;
/* command received ? */
sbit cmd_received = micro_status^0;
sbit dir_left = micro_status^1;
sbit dir_right = micro_status^2;
/* was byte sent by the uart */
sbit sent = micro_status^3;
/* over current on motor status */
sbit over = micro_status^4;
/* button interrupt */
sbit button_int = micro_status^5;
/* ir detection enable */
sbit led_enable = micro_status^6;
/* command */
sbit uart_busy = micro_status^7;
/* for debounce, last button state */
sbit button_last = micro_status^8;
/* block command sending while button interrupt not sent */
sbit button_sent = micro_status^9;
/* debouncing status */
sbit debounce_ir = micro_status^10;
sbit debounce_button = micro_status^11;
sbit adc_batt = micro_status^12;
sbit adc_base = micro_status^13;
sbit adc_temp = micro_status^14;

#define IR_START        0x1
#define IR_PAUSE        0x2
#define IR_BETWEEN      0x3
#define IR_SHORT        0x4
#define IR_LONG         0x5
#define IR_CLK          0x6

#define ACK            0x80
#define BUTTON_PRESSED 0x01
#define CMD_MOTEUR     0x01
#define CMD_STATUS     0x02
#define CMD_CHARGE     0x03
#define CMD_IR         0x04
#define CMD_PWM_STATUS 0x05

#define DEBOUNCE_IR      0
#define DEBOUNCE_BUTTON  1

/* state for leds, this is could be improved */
/* previous signal */
char data led_prev = 0x0;
/* state machine for leds detection */
#define VALID  0x0
#define INVALID 0x1
#define ACC 0x2
char data led_state = INVALID;
/* leds we saw since we last sent them */
char data led = 0;
/* signal we are processing */
char data led_process;
char data st = 1;

/* should be either shortened or moved to the main loop */
void do_irleds(void) {
	char idx = P0 & 0x80;

	if (TF0 || TH0 > 0x39 || (TH0 > 0x23 && !idx) ) {  /* timer0 interrupt or > 2.38 ms */ /* pause between groups of 4 leds */
		led_state = VALID;                             /* > 1.63 ms */ /* between leds */
		led_prev = IR_PAUSE;
		led_process = 0;
		st = 0x1;
		TF0 = 0;
		return; 
	}

	TF0 = 0; /* clear timer0 interrupt pending */

	/* no point in going further if we aren't in the correct state */
	if (led_state == INVALID) {
		return;
	}

	if (TH0 > 0x23) { /* START or STOP */ /*  t_pulse > 1.63 ms, also idx = 1 */
		if (led_prev == IR_PAUSE) { /* START */
			led_state = ACC;
			led_prev = IR_START;
			return;
		} else if (led_prev == IR_CLK) { /* STOP */
			led_state = INVALID;
			led |= 1 << led_process;
			return;
		} else {
			led_state = INVALID;
			return;
		}
	}

	/* no point in going further if we aren't in the correct state */
	if (led_state != ACC) {
		return;
	}

	if (TH0 < 0x13) { /* < 0.794 ms */
		idx = IR_SHORT;
	} else { /* TH0 < 0x23, 1.63 ms */
		idx = IR_LONG;
	}

	if (led_prev != IR_CLK) {
		led_prev = IR_CLK;
		return;
	}
	
	/* led_prev = IR_CLK at that point */
	led_prev = idx;

	if (idx == IR_LONG) {
		led_process |= (0x3 & st);
	}

	st = 0x2;
}

/* which: 0 => leds ~80us, 1 => button */
void debounce(bit which) {
	if (which == DEBOUNCE_BUTTON) {
		/* debounce by ~370us */
		TMR2L = 0x0;
	 	TMR2H = 0xFD;
	 	debounce_button = 1;
	} else {
		/* debounce by ~80us */
		TMR2L = 0x60;
		TMR2H = 0xFF;
		debounce_ir = 1;
	}

	if (!TR2) { /* debounce not in place */
		ET2 = 1; /* enable timer 2 interrupt */
		TR2 = 1; /* enable timer 2 */
	}
}

/* int1 interrupt, infra-red */
void ir_interrupt(void) interrupt 2 {
	/* disable for debounce */
	EX1 = 0;
	/* stop T0 */
	TR0 = 0;

	do_irleds();

	TL0 = TH0 = 0;
	/* change int1 polarity */
	IT01CF ^= 0x80;

	/* debounce by ~80us */
	debounce(DEBOUNCE_IR);

	/* re-start T0 */
	TR0 = 1;
}

/* debounce interrupt / timer 2 */
void debounce_int(void) interrupt 5 {
	ET2 = TR2 = 0; /* disable interrupt & timer 2 */
	
	if (debounce_ir) { /* ir debounce */
		debounce_ir = 0;
		/* enable int1 */
		EX1 = 1;
	}
	
	if (debounce_button) { /* button debounce */
		debounce_button = 0;
		if (!!(P0 & 0x40) == button_last) {	/* genuine button pressed event */
			button_int = 1;
		} else {
			EX0 = 1;
		}
	}
}

void send_uart(char byte) {
 	while (sent);
	sent = 1;
	SBUF0 = byte;
}

/* button / int0 interrupt */
void button_interrupt(void) interrupt 0 {
    /* disable int0 */
	EX0 = 0;
	debounce(DEBOUNCE_BUTTON);
	button_last = !!(P0 & 0x40);
}

/* motor current */
void adc_window_interrupt(void) interrupt 9 {
	over = 1;
}

/* adc interrupt */
void adc_interrupt(void) interrupt 10 { 
	AD0INT = 0;

	if (adc_batt) {
		/* save v_batt */
		adc[0] &= 0xFC;
		adc[0] |= ADC0H;
		adc[1] = ADC0L;
	} else if (adc_base) {
		/* save v_dc */
		adc[2] = ADC0L;
		adc[0] &= 0xF3;
		adc[0] |= ADC0H << 2;
	} else if (adc_temp) {
		/* save temp */
		adc[3] = ADC0L;
		adc[0] &= 0xCF;
		adc[0] |= ADC0H << 4;
	}
}

/* uart interrupt */
void uart_interrupt(void) interrupt 4 {
	if (SCON0 & 0x1) { /* rx */
		uart_busy = 1;
		if (offset == 0) { /* not in communication*/
			cmd[0] = SBUF0;
			if ((cmd[0] & 0x0F) != CMD_MOTEUR) { /* moteur is 3 bytes long, the rest is 1 byte */
				cmd_received = 1;
			} else {
				offset = 1;
			}
		} else if (offset < 3) { /* max is 3 bytes long */ 
			cmd[offset] = SBUF0;
			offset++;
		}
		if (offset == 3) {
			cmd_received = 1;
		}
		/* wait for button interrupt to be sent */
		while(button_sent);
		send_uart(ACK);
	}

	if (SCON0 & 0x2) { /* tx */
		/* first word of battery was sent */
		if (send_offset == 5) {
			uart_busy = 0;
			send_offset = 0;
		}
		if (send_offset)
			send_offset++;
		
		sent = 0;
	}

	/* clear flag */
	SCON0 &= ~0x03;
}


void do_motor(void) {
	char left, right;
	char skip = 0;

	left = !!(cmd[0] & 0x80);
	right = !!(cmd[0] & 0x40);

	/* disable motor */
	if (cmd[1] == 0) {
		 /* disable pwm */
		 PCA0CPM0 = 0;
		 /* force pins to low */
		 P0 &= 0xFC;
	} else {
		/* 8 bit timer */
		PCA0CPM0 = 0x42;
	}

	if (cmd[2] == 0) {
		/* disable pwm */
		 PCA0CPM1 = 0;
		 /* force pins to low */
		 P0 &= 0xF3;
	} else {
		/* 8 bit timer */
		PCA0CPM1 = 0x42;
	}

	/* set new val of pwm */
	PCA0CPH0 = cmd[1];
	PCA0CPH1 = cmd[2];

	/* we need to change the xbar */
	if (motor_left == 0 || motor_right == 0 || left != dir_left || right != dir_right) {
		/* disable crossbar */
		XBR1 &= ~0x40;
		/* set pins to low */
		P0 &= 0xF0;
		if (left) {
			skip = 0x2;
		} else {
			skip = 0x1;
		}
		if (right) {
			skip |= 0x4;
		} else {
			skip |= 0x8;
		}
		/* change xbar */
		P0SKIP = (P0SKIP & F0) | skip;
		/* reenable xbar */
		XBR1 |= 0x40;
	}
	
	motor_left = cmd[1];
	motor_right = cmd[2];
	dir_left = left;
	dir_right = right;

	return;
}

void pca_int(void) interrupt 11 {
	if (adc_base) {
		AMX0P = 0x10;
		adc_batt = 0;
		adc_base = 0;
		adc_temp = 1;
	} else if (adc_batt) {
		AMX0P = 0x09;
		adc_batt = 0;
		adc_base = 1;
		adc_temp = 0;
	} else if (adc_temp) {
		AMX0P = 0x08;
		adc_batt = 1;
		adc_base = 0;
		adc_temp = 0;
	}
	AD0BUSY = 1;
	CF = 0;
	CCF2 = 0;
}

/* do_charge */
void do_charge(void) {
	P1 = (P1 & 0x7F) | (cmd[0] & 0x80);
}

/* do_status */
void do_status(void) {
	send_offset = 1;
	send[0] = (P1 & 0x80) | (P0 & 0x40) | adc[0];
	send[1] = adc[1];
	send[2] = adc[2];
	send[3] = 0x0F & led;
	send[4] = adc[3];
	led = 0;
	send_uart(send[0]);
}

/* enable ir detection */
void do_ir(void) {
	led_enable = !!(cmd[0] & 0x80);
	EX1 = led_enable;
}

int main(void) {
	Init_Device();

	P0 = 0xC0;
	/* disable max1873, on P1.7 */
	P1 = 0x80;

	TR0 = 1;
	AMX0P = 0x8;
	adc_batt = 1;

	while (1) {
		if (cmd_received) {
			char com = cmd[0] & 0x0F;
			if (com == CMD_MOTEUR) { /* motor */
				do_motor();
				uart_busy = 0;
			} else if (com == CMD_CHARGE) {
				do_charge();
				uart_busy = 0;
			} else if (com == CMD_STATUS) {
				do_status();
			} else if (com == CMD_IR) {
				do_ir();
				uart_busy = 0;
			}
			offset = 0;
			cmd_received = 0;
		}
		
		if (button_int && !uart_busy) {
			button_sent = 1;
			send_uart((P0 & 0x40) | BUTTON_PRESSED);
			button_sent = 0;
			/* change polarity of interrupt */
			IT01CF ^= 0x08;
			button_int = 0;
			/* reenable int0 */
			IE0 = 0;
			EX0 = 1;
		}

 		/* adc conversion complete */
		if (send_offset) {
			send_uart(send[send_offset-1]);
		}
	}
}
