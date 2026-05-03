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

/* $Id: set_reg.c 1825 2008-03-24 15:14:10Z bagland $ */
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>

#define MAP_SIZE 4096
#define MAP_MASK (MAP_SIZE-1)

static int setmem(unsigned int addr, unsigned int value) {
    void *map, *regaddr;
    unsigned int val;
    int fd;

    fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (fd < 0) {
    	perror("open(\"/dev/mem\")");
    	exit(1);
    }


    map = mmap(0, MAP_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, addr & ~MAP_MASK);
    if (map == (void *) -1) {
    	perror("mmap()");
    	exit(1);
    }

    regaddr = map + (addr & MAP_MASK);

    *(volatile unsigned int*) regaddr = value;
    munmap(0, MAP_SIZE);
    
    return val;
}

int main(int argc, char **argv) {
    unsigned long addr;
    unsigned long value;
    char *endptr;
    
    if (argc != 3) {
    	printf("wrong number of arg\n");
    	exit(1);
    }
    
    addr = strtoul(argv[1], &endptr, 16);
    addr &= 0xFFFFFFFF;
    if (argv[1] == 0 || *endptr != 0) {
    	printf("\'%s\' is not a valid argument", argv[1]);
    	return 0;
    }

    value = strtoul(argv[2], &endptr, 16);
    value &= 0xFFFFFFFF;
    if (argv[2] == 0 || *endptr != 0) {
    	printf("\'%s\' is not a valid argument", argv[2]);
    	return 0;
    }
    
    setmem(addr, value);
    
    return 0;
}

