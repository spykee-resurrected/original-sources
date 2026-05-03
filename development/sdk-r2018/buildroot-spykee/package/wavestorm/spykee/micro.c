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

#include "cmds.h"
#include "log.h"
#include "mic/mic.h"
#include "misc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <linux/soundcard.h>
#include <sys/ioctl.h>

#define DEVICE_MIC "/dev/dsp1"
#define DATA_CSV "/tmp/mic.csv"
#define SAMPLE_RATE 16000

/* return fd or -1 */
int init_mic(int sr, int bps, int format) {
	int fd_mic = -1;
	fd_mic = open(DEVICE_MIC, O_RDONLY);
		
	if(fd_mic == -1) {
		log_perror(LOG_ERR, "opening " DEVICE_MIC);
		return -1;
	}
		
	// suspend the application until all samples have been played
	if(ioctl(fd_mic, SNDCTL_DSP_SYNC, NULL) < 0) {
		log_perror(LOG_ERR, "ioctl(SNDCTL_DSP_SYNC):");
		goto err;
	}
	
	if(ioctl(fd_mic, SNDCTL_DSP_SETFMT, &format) < 0) {
		log_perror(LOG_ERR, "error: ioctl(SNDCTL_DSP_SETFMT)");
		goto err;
	}
	
	if(ioctl(fd_mic, SNDCTL_DSP_SAMPLESIZE, &bps) < 0) {
		log_perror(LOG_ERR, "ioctl(SNDCTL_DSP_SAMPLESIZE)");
		goto err;
	}
		
	if(ioctl(fd_mic, SNDCTL_DSP_SPEED, &sr) < 0) {
		log_perror(LOG_ERR, "ioctl(SNDCTL_DSP_SPEED):");
		goto err;
	}
	
	return fd_mic;
	
err:
	close(fd_mic);
	return -1;
}


int micro(int argc, char *argv[]) {
	int fd_mic;
	int format = AFMT_S16_LE, bps = 16, sr = SAMPLE_RATE;
	int16_t *data;
	int len, size, sec;
	int i;
	float **amplitude;
	float dom_freq, max;
	FILE *f;
	
	if (argc != 3) {
		fprintf(stderr, "usage: mnft_test microphone [sec]\n");
		return 0;
	}
	
	if (is_integer(argv[2], 0, 0, &sec)) {
		fprintf(stderr, "usage: mnft_test microphone [sec]");
		return 0;
	}
	
	size = sec * sizeof(int16_t) * sr;
		
	fd_mic = init_mic(sr, bps, format);
	if (fd_mic == -1) {
		goto err;
	}
	
	data = (int16_t *) malloc(size*sizeof(char));

	fprintf(stdout, "Capturing microphone input\n");
	fflush(stdout);
	len = read(fd_mic, (char *) data, size);
	if (len != size) {
		log_perror(LOG_ERR, "reading " DEVICE_MIC);
		goto err;
	}
	
	fprintf(stdout, "Calculating\n");
	fflush(stdout);
    samples_fft(size/2, data, sr, &amplitude, &dom_freq, &max);

    fprintf(stdout,"dominant frequency : %f\n", dom_freq);
    fprintf(stdout,"amplitude max : %f\n", max);
    fflush(stdout);
    f = fopen(DATA_CSV, "w");
    if (f == NULL) {
    	perror(DATA_CSV);
    	return 0;
    }

    /* cut off at sample_rate / 2 */
    for ( i = 1; i <  size/2 && amplitude[0][i] < sr/2; i++) {
        fprintf(f,"%f\t%f\n", amplitude[0][i], amplitude[1][i]);
    }
    fclose(f);
	
	return 0;
err:
	fprintf(stderr, "There were errors\n");
	return 1;
}
