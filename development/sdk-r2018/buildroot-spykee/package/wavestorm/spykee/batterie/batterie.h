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

/* $Id: batterie.h 325 2008-03-24 15:14:25Z bagland $ */
#ifndef BATTERIE_H_
#define BATTERIE_H_

struct curve {
    float inf_x_max;
    float inf_y_max;
    float max_distance;
    float *sample_x;
    float *sample_y;
    unsigned int sample_size;
    unsigned int count;
    unsigned int df;
    unsigned int confidence_index;
    unsigned int decr;
};

extern int batt_add_sample(struct curve *c, float val);
extern void batt_init(struct curve **c, int df, float confidence, float max_distance);
extern void batt_free(struct curve *c);

#define BATT_END      0
#define BATT_CONTINUE 1

#endif /*BATTERIE_H_*/
