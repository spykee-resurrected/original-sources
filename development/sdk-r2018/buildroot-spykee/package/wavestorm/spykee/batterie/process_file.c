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

/* $Id: process_file.c 325 2008-03-24 15:14:25Z bagland $ */

#include "batterie.h"

int process_file( FILE *file, unsigned int df, float confidence, float max_distance ) {
    float value;
    unsigned int count = 0;
    unsigned int ret = 0;
    struct curve *c;

    c.df = df;
    c.max_distance = max_distance;
    c.confidence_index = confidence_index_from_array( confidence );
    c.inf_x_max = 0.0;
    c.inf_y_max = 0.0;
    c.count = 0;
    c.decr = 0;
    c.sample_size = c.df+1;
    c.sample_x = (float *) malloc( (c.df+1) * sizeof(float) );
    c.sample_y = (float *) malloc( (c.df+1) * sizeof(float) );

    while ( !feof(file) ) {
        fscanf( file, "%f\n" ,&value);
        ret = add_new_value( &c, (float) count, value);

        if ( ret == 1 ) {
            fprintf(stderr,"End of charge detected at index %d\n", count);
            return ret;
        }

        count++;
    }
    
    free( c.sample_x );
    free( c.sample_y );

    return 0;
}

int main(int argc, char **argv) {
    FILE *file = NULL;

    /* degrees of freedom */
    unsigned int df = 15;

    /* confidence level */
    float confidence = 0.99;

    /* distance of 10 mV */
    float max_distance = 0.01;

    if ( argc < 2 ) {
        file = stdin;
    }
    else if ( argc == 2 ) {
        file = fopen( argv[1], "r" );
        if ( !file ) {
            fprintf(stderr,"Unable to open file %s\n", argv[1] );
            exit(1);
        }
    }
    else {
        fprintf(stderr,"usage : %s [file]\n", argv[0] );
        exit(1);
    }

    process_file( file, df, confidence, max_distance ); 


    return 0;
}
