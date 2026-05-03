/* This program manages the 4 LED system for the Spykee electrical base
 *
 * Copyright 2007-2008 WaveStorm SAS
 * All rights Reserved
 * $Id: base.c 192 2008-03-24 15:14:37Z bagland $
 * Target: C8051F30x
*/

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


#include "C8051F300.h"
#include "init.h"

sbit led1 = P0 ^ 4;
sbit led2 = P0 ^ 3;
sbit led3 = P0 ^ 2;
sbit led4 = P0 ^ 1;
sbit PORTEUSE = P0 ^ 0;


#define TIME_BEFORE_NEW_SIGNAL 14
#define T_START 10
#define T_STOP 10

char idata led1_sig[] = { 
		1,1,1,1,1,1,0,0,0,
		1,1,1,1,1,1,0,0,0,
		1,1,1,1,1,1,
};

char idata led2_sig[] = {
		1,1,1,1,1,1,0,0,0,
		1,1,1,1,1,1,0,0,0,0,0,0,
		1,1,1,1,1,1,
};

char idata led3_sig[] = { 
		1,1,1,1,1,1,0,0,0,0,0,0,
		1,1,1,1,1,1,0,0,0,
		1,1,1,1,1,1,
};

char idata led4_sig[] = {
		1,1,1,1,1,1,0,0,0,0,0,0,
		1,1,1,1,1,1,0,0,0,0,0,0,
		1,1,1,1,1,1,
};

#define led1_sig_length sizeof(led1_sig)
#define led2_sig_length sizeof(led2_sig)
#define led3_sig_length sizeof(led3_sig)
#define led4_sig_length sizeof(led4_sig)

static unsigned char data cycle = 0;
static unsigned char data led_nb = 1;

/* timer 1 */
/* generate the signal */
void timer1_int(void) interrupt 3 {
	if (led_nb == 1) {			                                                    /* If working on first signal - same behaviour for code underneath */
		if (cycle < T_START)			                                            /* First writting the 8 low bit signal header */
			led1 = 0;
		else if (cycle < led1_sig_length + T_START)	                                /* Giving the signal value to output */
			led1 = led1_sig[cycle - T_START];
		else if (cycle < led1_sig_length + T_START + T_STOP)	                    /* Writing the 8 final low bites to end signal */
			led1 = 0;
		else if (cycle == led1_sig_length + T_START + T_STOP)	                    /* Pin back to initial state 1 */
			led1 = 1;
		
		cycle++;
		if (cycle > led1_sig_length + T_START + T_STOP + TIME_BEFORE_NEW_SIGNAL) {	/* If signal transmitted, we need to pass to another one */
			cycle = 0;
			led_nb = 2;
		}
	} else if (led_nb == 2) {	/* Same as above */
		if (cycle < T_START)
			led2 = 0;
		else if (cycle < led2_sig_length + T_START)
			led2 = led2_sig[cycle - T_START];
		else if (cycle < led2_sig_length + T_START + T_STOP)
			led2 = 0;
		else if (cycle == led2_sig_length + T_START + T_STOP)
			led2 = 1;
		
		cycle++;
		if (cycle > led2_sig_length + T_START + T_STOP + TIME_BEFORE_NEW_SIGNAL) {
			cycle = 0;
			led_nb = 3;
		}
	} else if (led_nb == 3) {	/* Same as above */
		if (cycle < T_START)
			led3 = 0;
		else if (cycle < led3_sig_length + T_START)
			led3 = led3_sig[cycle - T_START];
		else if (cycle < led3_sig_length + T_START + T_STOP)
			led3 = 0;
		else if (cycle == led3_sig_length + T_START + T_STOP)
			led3 = 1;
		
		cycle++;
		if (cycle > led3_sig_length + T_START + T_STOP + TIME_BEFORE_NEW_SIGNAL) {
			cycle = 0;
			led_nb = 4;
		}
	} else if (led_nb == 4) {	/* Same as above */
		if (cycle < T_START)
			led4 = 0;
		else if (cycle < led4_sig_length + T_START)
			led4 = led4_sig[cycle - T_START];
		else if (cycle < led4_sig_length + T_START + T_STOP)
			led4 = 0;
		else if (cycle == led4_sig_length + T_START + T_STOP)
			led4 = 1;
		
		cycle++;
		if (cycle > led4_sig_length + T_START + T_STOP + TIME_BEFORE_NEW_SIGNAL) {
			cycle = 0;
			led_nb = 1;
		}
	}
}

/* timer 2 */
/* generate the carrier frequency */
void timer2_int(void) interrupt 5 {
	PORTEUSE = ~PORTEUSE;

	TMR2CN &= 0x3F;
}

int main(void) {
	Init_Device();

	P0 = 0x00;
	while (1) {};
}
