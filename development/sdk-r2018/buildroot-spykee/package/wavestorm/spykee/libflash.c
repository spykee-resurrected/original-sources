/*
 * Copyright (c) 2d3D, Inc.
 * Written by Abraham vd Merwe <abraham@2d3d.co.za>
 * All rights reserved.
 *
 * $Id: flashcp.c,v 1.4 2004/05/05 20:46:28 gleixner Exp $
 *
 * Renamed to flashcp.c to avoid conflicts with fcp from fsh package
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *          notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *          notice, this list of conditions and the following disclaimer in the
 *          documentation and/or other materials provided with the distribution.
 * 3. Neither the name of the author nor the names of other contributors
 *          may be used to endorse or promote products derived from this software
 *          without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <mtd/mtd-user.h>
#include <getopt.h>
#include <syslog.h>

#include "log.h"

/* for debugging purposes only */
#ifdef DEBUG
#undef DEBUG
#define DEBUG(fmt,args...) { log_msg (LOG_ERR|LOG_LOCAL1,"%d: ",__LINE__); log_msg (LOG_ERR|LOG_LOCAL1,fmt,## args); }
#else
#undef DEBUG
#define DEBUG(fmt,args...)
#endif

/* size of read/write buffer */
#define BUFSIZE (10 * 1024)

static int safe_open(const char *pathname, int flags) {
	int fd;

	fd = open(pathname, flags);
	if (fd < 0) {
		log_msg(LOG_ERR | LOG_LOCAL1, "While trying to open %s", pathname);
		if (flags & O_RDWR)
			log_msg(LOG_ERR | LOG_LOCAL1, " for read/write access");
		else if (flags & O_RDONLY)
			log_msg(LOG_ERR | LOG_LOCAL1, " for read access");
		else if (flags & O_WRONLY)
			log_msg(LOG_ERR | LOG_LOCAL1, " for write access");
		log_msg(LOG_ERR | LOG_LOCAL1, ": %m\n");
		return -1;
	}

	return fd;
}

static int safe_read(int fd, const char *filename, void *buf, size_t count) {
	ssize_t result;

	result = read(fd, buf, count);
	if (count != result) {
		if (result < 0) {
			log_msg(LOG_ERR | LOG_LOCAL1, "While reading data from %s: %m\n", filename);
			return -1;
		}
		log_msg(LOG_ERR | LOG_LOCAL1, "Short read count returned while reading from %s\n", filename);
		return -1;
	}
	return 0;
}

static int safe_rewind(int fd, const char *filename) {
	if (lseek(fd, 0L, SEEK_SET) < 0) {
		log_msg(LOG_ERR | LOG_LOCAL1, "While seeking to start of %s: %m\n", filename);
		return -1;
	}
	return 0;
}

/******************************************************************************/

int flash(char *mem, uint32_t len, char *device) {
	int i;
	size_t result, size, written;
	struct mtd_info_user mtd;
	struct erase_info_user erase;
	unsigned char dest[BUFSIZE];
	int dev_fd = -1;
	int err_code = -1;

	/* get some info about the flash device */
	dev_fd = safe_open(device, O_SYNC | O_RDWR);
	if (dev_fd == -1) {
		err_code = -1;
		goto cleanup;
	}

	if (ioctl(dev_fd, MEMGETINFO, &mtd) < 0) {
		DEBUG("ioctl(): %m\n");
		log_msg(LOG_ERR | LOG_LOCAL1, "This doesn't seem to be a valid MTD flash device!\n");
		goto cleanup;
	}

	/* does it fit into the device/partition? */
	if (len > mtd.size) {
		err_code = -1;
		log_msg(LOG_ERR | LOG_LOCAL1, "won't fit into %s!\n", device);
		goto cleanup;
	}

   /*****************************************************
    * erase enough blocks so that we can write the file *
   	*****************************************************/

#warning "Check for smaller erase regions"

	erase.start = 0;
	/* erase.length multiple of mtd.erasesize */
	erase.length = len & ~(mtd.erasesize - 1);
	if (len % mtd.erasesize)
		erase.length += mtd.erasesize;

	/* erase the whole chunk in one shot */
	if (ioctl(dev_fd, MEMERASE, &erase) < 0) {
		log_msg(LOG_ERR | LOG_LOCAL1, "While erasing blocks from 0x%.8x-0x%.8x on %s: %m\n", (unsigned int) erase.start, (unsigned int) (erase.start + erase.length), device);
		err_code = -1;
		goto cleanup;
	}

	DEBUG("Erased %u / %luk bytes\n", erase.length, len);

   /**********************************
    * write the entire file to flash *
    **********************************/

	size = len;
	i = BUFSIZE;
	written = 0;
	while (size) {
		if (size < BUFSIZE)
			i = size;

		/* write to device */
		result = write(dev_fd, &mem[written], i);
		if (i != result) {
			if (result < 0) {
				log_msg(LOG_ERR | LOG_LOCAL1, "While writing data to 0x%.8x-0x%.8x on %s: %m\n", (unsigned int) written, (unsigned int) written + i, device);
				err_code = -1;
				goto cleanup;
			}
			log_msg(LOG_ERR | LOG_LOCAL1, "Short write count returned while writing to x%.8x-0x%.8x on %s: %d/%lu bytes written to flash\n", (unsigned int) written, (unsigned int) written + i, device, (unsigned int) (written + result), (long unsigned int) len);
			err_code = -1;
			goto cleanup;
		}

		written += i;
		size -= i;
	}
	DEBUG("Wrote %d / %luk bytes\n", written, len);

   /**********************************
    * verify that flash == file data *
    **********************************/

	if (safe_rewind(dev_fd, device) == -1) {
		err_code = -1;
		goto cleanup;
	}

	size = len;
	i = BUFSIZE;
	written = 0;
	while (size) {
		if (size < BUFSIZE)
			i = size;

		/* read from device */
		if (safe_read(dev_fd, device, dest, i) == -1) {
			err_code = -1;
			goto cleanup;
		}

		/* compare buffers */
		if (memcmp(&mem[written], dest, i)) {
			log_msg(LOG_ERR | LOG_LOCAL1, "File does not seem to match flash data. First mismatch at 0x%.8x-0x%.8x\n", (unsigned int) written, (unsigned int) written + i);
			err_code = -1;
			goto cleanup;
		}

		written += i;
		size -= i;
	}

	DEBUG("Verified %d / %luk bytes\n", written, len);

	err_code = 0;

  cleanup:
	if (dev_fd != -1) {
		close(dev_fd);
	}

	return err_code;
}
