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

/* $Id: robot_log.c 1825 2008-03-24 15:14:10Z bagland $ */

#include <stdio.h>
#include <stdlib.h>
#include <sys/file.h>
#include <unistd.h>
#include <time.h>

#define LOG_LOCK "/tmp/.log_lock"
#define LOG_FILE "/tmp/log"

static int fd_lock = -1;

int lock(void) {
    fd_lock = open(LOG_LOCK, O_RDONLY| O_CREAT);
    
    if (fd_lock < 0)
    	return fd_lock;

    return flock(fd_lock, LOCK_EX);
}

static int unlock(void) {
    flock(fd_lock, LOCK_UN);
    close(fd_lock);
    fd_lock = -1;
    
    return 0;
}


int main(int argc, char **argv) {
	FILE *log_file;
	int i;
	
	if (argc < 2) {
		fprintf(stderr, "Usage: %s <log index> [args] ...\n", argv[0]);
		return 0;
	}
	
	if (lock() < 0) {
		fprintf(stderr, "Couldn't take lock\n");
		return 0;
	}
	
	log_file = fopen(LOG_FILE, "a");
	if (log_file == NULL) {
		fprintf(stderr, "Couldn't open log file\n");
		unlock();
	}
	
	fprintf(log_file, "%d\t", (int) time(NULL));
	
	for(i=1; i< argc;i++) {
		fprintf(log_file, "%s\t", argv[i]);
	}
	fprintf(log_file, "\n");
	
	fclose(log_file);
	unlock();
	
	return 0;
}
