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

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <math.h>
#include "fourier.h"

static int prev_power_of_two(int k) {
    int i;
    
    for ( i = 1; i < sizeof(int) * 8; i = i * 2)
        k = k | k >> i;

    return (k+1) >> 1;
}

static float FindDominantFrequency (
    int numSamples,           // total number of frequency samples in buffer
    int windowSize,           // width of search window (experiment with this; try 4)
    float *real,             // real coefficient buffer
    float *imag,             // imaginary coefficient buffer
    float *ampl,             // work buffer for holding r*r+i*i values
    float samplingRate,     // sampling rate expressed in samples/second [Hz]
    float *amplitude )           // amplitude at freq
{
    int i, i2;
    int index = 0;
    const int n = numSamples/2;   // number of positive frequencies.
    float maxWeight = -1.0;
    float centerFreq = -1.0;

    // Pre-calculate amplitude values in the buffer provided by the caller.
    // This makes the code a lot more efficient.

    for ( i=0; i<n; i++ )
    {
        ampl[i] = real[i]*real[i] + imag[i]*imag[i];
    }

    ampl[0] = 0.0;

    // In the following loop, i1 is the left side of the window
    // and i2 is the right side.


    for ( i2 = windowSize; i2 < n; i2++ )
    {
        const int i1 = i2 - windowSize;
        int i;

        float moment = 0.0;
        float weight = 0.0;

        for ( i=i1; i<=i2; i++ )
        {
            weight += ampl[i];
            moment += (float)(i * ampl[i]);
        }
        
        if ( weight > maxWeight )
        {
            maxWeight = weight;
            centerFreq = moment / weight;
            index = i;
        }
    }

    *amplitude = 10*logf( ampl[index]/(real[0]*real[0]+imag[0]*imag[0]) ) / logf( 10.0 );
    return samplingRate * centerFreq / (float)numSamples;
}

/* data has nr_samples little endian signed 16-bit samples */
int samples_fft(int nr_samples, int16_t *data, int sample_rate, float ***amplitude, float *dom_freq, float *amp_max)
{
    int i;
    float *data_in = NULL;
    float *r_out = NULL;
    float *i_out = NULL;
    
    /* adjust to nearest power of two */
    nr_samples = prev_power_of_two(nr_samples);

    r_out = (float *) malloc( sizeof(float) * nr_samples);
    i_out = (float *) malloc( sizeof(float) * nr_samples);
    data_in = (float *) malloc( sizeof(float) * nr_samples);
    *amplitude = (float **) malloc(2*sizeof(float *));
    (*amplitude)[0] = (float *) malloc(sizeof(float *)*nr_samples);
    (*amplitude)[1] = (float *) malloc(sizeof(float *)*nr_samples);
    
#warning "only works for le processors"
    for (i = 0; i < nr_samples; i++) {
        data_in[i] = (float) data[i];
    }

    fft_float(nr_samples, 0, data_in, NULL, r_out, i_out );

    *dom_freq = FindDominantFrequency(nr_samples, 16, r_out, i_out, (*amplitude)[1], sample_rate, amp_max);

    for ( i = 1; i < nr_samples ; i++) {
    	(*amplitude)[0][i] = ((float)i)*sample_rate/nr_samples;
    	(*amplitude)[1][i] = 10*logf( (*amplitude)[1][i] / (r_out[0]*r_out[0]+i_out[0]*i_out[0]) ) / logf( 10.0 );
    }
    
    return 0;
}
