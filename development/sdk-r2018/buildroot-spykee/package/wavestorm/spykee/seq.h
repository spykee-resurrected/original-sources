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

#ifndef SEQ_H_
#define SEQ_H_
/* $Id: seq.h 1825 2008-03-24 15:14:10Z bagland $ */

#include <stdlib.h>
#include <stdio.h>

struct sequence {
	char *id;
	struct seq *l0;
	struct seq *l1;
	struct seq *l2;
	struct seq *l3;
};

extern struct sequence all_sequence[50];
extern int cur_seq;
extern int parse_error;

extern int yyparse(void);

enum seq_type { SEQ_ARRAY, SEQ_COMPOSE };

struct seq;
struct seq_array {
	int n;
	int idx;
	int array[30];
};

union seq_data {
	struct seq *seq;
	struct seq_array *array;
};

struct seq {
	enum seq_type type;
	union seq_data data;
	/* number of repetition of this sequence */
	int num_rep;
	/* pointer to next sequence */
	struct seq *next, *parent;
	/* internal state */
	int idx;
};

extern void set_file(FILE * fp);

#endif							/*SEQ_H_ */
