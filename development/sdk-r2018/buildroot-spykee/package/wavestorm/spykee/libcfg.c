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
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>

#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <string.h>
#include <alloca.h>

#include "config.h"
#include "cfg.h"
#include "flash.h"
#include "log.h"
#include "misc.h"

/* return mem else NULL*/
static void *cfg_attach(void);
static void cfg_detach(void *addr);

/* 0 => ok, else error */
static int cfg_lock(void);
static int cfg_unlock(void);

static int cfg_init_from_file(char *);

static int check_mem(char *mem, int size);

/* return length of data in shared mem or < 0 on error */
static int cfg_set_mem(char *shared_mem, uint32_t size, char *key, char *value);
static char *cfg_get_mem(char *shared_mem, uint32_t size, char *key);
/* return length of data in shared mem or < 0 on error */
static int cfg_rm_mem(char *shared_mem, uint32_t size, char *key);

int cfg_init(void) {
	return cfg_init_from_file(CONFIG_MTD_DEVICE);
}

int cfg_init_from_file(char *file) {
	struct stat stat_buf;
	key_t key;
	int fd, fd_config = -1;
	int shm_id = -1, sem_id = -1;
	uint32_t size;
	void *shared_mem = NULL;
	int err_code = 0;

	/* create file if it doesn't exist */
	if ((fd = open(CONFIG_IPC_FILE, O_WRONLY | O_CREAT | O_EXCL, 0600)) == -1) {
		if (errno != EEXIST) {
			perror("create file ...");
			return -1;
		}
	} else {
		close(fd);
	}

	/* get ipc key */
	if ((key = ftok(CONFIG_IPC_FILE, CONFIG_IPC_ID)) == -1) {
		perror("ftok");
		return -1;
	}

	/* init semaphore */
	if ((sem_id = semget(key, 1, IPC_CREAT | 0600)) == -1) {
		perror("semget");
		return -1;
	}

	if (semctl(sem_id, 0, SETVAL, 1) == -1) {
		perror("semctl");
		err_code = -1;
		goto cleanup;
	}

	/* get shared mem segment */
	if ((shm_id = shmget(key, CONFIG_SIZE, IPC_CREAT | 0600)) == -1) {
		perror("shmget");
		err_code = -1;
		goto cleanup;
	}

	/* attach to the segment */
	if ((shared_mem = shmat(shm_id, NULL, 0)) == (void *) -1) {
		perror("shmat");
		err_code = -1;
		goto cleanup;
	}

	/* open config file and dump it into the shared mem segment */
	fd_config = open(file, O_RDONLY | O_CREAT);
	if (fd_config == -1) {
		perror("open");
		err_code = -1;
		goto cleanup;
	}

	if (stat(CONFIG_MTD_DEVICE, &stat_buf) == -1) {
		perror("stat");
		err_code = -1;
		goto cleanup;
	}

	if (stat_buf.st_size > CONFIG_SIZE) {
		printf("config file too big, %d > %d ...", (int) stat_buf.st_size, CONFIG_SIZE);
		err_code = -1;
		goto cleanup;
	}

	if (read(fd_config, shared_mem, sizeof(uint32_t)) == -1) {
		perror("read");
		err_code = -1;
		goto cleanup;
	}

	size = ((uint32_t *) shared_mem)[0];

	if (size > CONFIG_SIZE-sizeof(uint32_t)) {
		fprintf(stderr, "size > CONFIG_SIZE-sizeof(uint32_t) \n");
		err_code = -1;
		goto cleanup;
	}

	if (size > sizeof(uint32_t)) {
		if (read(fd_config, shared_mem + sizeof(uint32_t), size) == -1) {
			perror("read");
			err_code = -1;
			goto cleanup;
		}
	}

	return 0;

  cleanup:
	if (shared_mem != NULL) {	/* detach from the shared mem segment */
		shmdt(shared_mem);
	}
	if (shm_id != -1) {			/* mark the segment for deletion */
		struct shmid_ds shm_buf;
		shmctl(shm_id, IPC_RMID, &shm_buf);
	}
	if (fd_config != -1) {
		close(fd_config);
	}
	if (sem_id != -1) {
		semctl(sem_id, 0, IPC_RMID, 1);
	}

	return err_code;
}

static void *cfg_attach(void) {
	key_t key;
	int shm_id;
	void *shared_mem;
	struct stat buf;

	/* check ipc file */
	if (stat(CONFIG_IPC_FILE, &buf) == -1) {
		perror("stat");
		return (void *) -1;
	}

	/* get ipc key */
	if ((key = ftok(CONFIG_IPC_FILE, CONFIG_IPC_ID)) == -1) {
		perror("ftok");
		return (void *) -1;
	}

	/* get shared mem segment */
	if ((shm_id = shmget(key, CONFIG_SIZE, 0)) == -1) {
		perror("shmget");
		return (void *) -1;
	}

	/* attach to the segment */
	if ((shared_mem = shmat(shm_id, NULL, 0)) == (void *) -1) {
		perror("shmat");
		return (void *) -1;
	}

	return shared_mem;
}

static void cfg_detach(void *addr) {
	shmdt(addr);

	return;
}

int cfg_lock(void) {
	key_t key;
	int sem_id;
	struct stat buf;
	struct sembuf sem_buf;

	/* check ipc file */
	if (stat(CONFIG_IPC_FILE, &buf) == -1) {
		perror("stat");
		return -1;
	}

	/* get ipc key */
	if ((key = ftok(CONFIG_IPC_FILE, CONFIG_IPC_ID)) == -1) {
		perror("ftok");
		return -1;
	}

	/* get shared mem segment */
	if ((sem_id = semget(key, 1, 0600)) == -1) {
		perror("semget");
		return -1;
	}

	sem_buf.sem_num = 0;
	sem_buf.sem_op = -1;		/* wait until sem_val is 0 */
	sem_buf.sem_flg = SEM_UNDO;

	if (semop(sem_id, &sem_buf, 1) == -1) {
		perror("semop");
		return -1;
	}

	return 0;
}


int cfg_unlock(void) {
	key_t key;
	int sem_id;
	struct stat buf;
	struct sembuf sem_buf;

	/* check ipc file */
	if (stat(CONFIG_IPC_FILE, &buf) == -1) {
		perror("stat");
		return -1;
	}

	/* get ipc key */
	if ((key = ftok(CONFIG_IPC_FILE, CONFIG_IPC_ID)) == -1) {
		perror("ftok");
		return -1;
	}

	/* get shared mem segment */
	if ((sem_id = semget(key, 1, 0600)) == -1) {
		perror("shmget");
		return -1;
	}

	sem_buf.sem_num = 0;
	sem_buf.sem_op = 1;			/* inc to 1 sem_val */
	sem_buf.sem_flg = SEM_UNDO;

	if (semop(sem_id, &sem_buf, 1) == -1) {
		perror("semop");
		return -1;
	}

	return 0;
}

/* return length of data in shared mem or < 0 on error */
/* FIXME: check for overflow */
int cfg_set_mem(char *shared_mem, uint32_t size, char *key, char *value) {
	char *ptr;
	int len_key, len_value, len_ptr;
	int err_code = -1;
	int len_curr;
	
	if (key == NULL || value == NULL) {
		return -1;
	}

	len_key = strlen(key);
	len_value = strlen(value);

	ptr = shared_mem;
	len_ptr = 0;

	/* empty config */
	if (size == 0) {
		sprintf(ptr, "%s=%s", key, value);
		size = len_key + len_value + 2;
		return size;
	}


	while (len_ptr < size) {
		len_curr = strlen(ptr);
		if (len_curr < (len_key + 1) || ptr[len_key] != '=' || memcmp(key, ptr, len_key) != 0) {	/* too small or no match */
			len_ptr += len_curr + 1;
			ptr += len_curr + 1;
			continue;
		}
		if (len_key + len_value + 1 != len_curr) {	/* move around */
			memmove(&ptr[len_key + len_value + 1], &ptr[len_curr], size - len_ptr - len_curr);
		}
		/* else same size, no need to move anything */
		memcpy(&ptr[len_key + 1], value, len_value);
		size += len_key + len_value + 1 - len_curr;
		err_code = size;
		return size;
	}
	
	sprintf(ptr, "%s=%s", key, value);
	size += len_key + len_value + 2;

	return size;
}


int cfg_set(char *key, char *value) {
	char *shared_mem;
	uint32_t size;
	int err_code, ret;
	
	if (key == NULL || value == NULL) {
		return -1;
	}

	if (cfg_lock() == -1) {
		return -1;
	}

	if ((shared_mem = (char *) cfg_attach()) == NULL) {
		err_code = -1;
		goto cleanup_lock;
	}
	
	size = ((uint32_t *) shared_mem)[0];
	
	ret = cfg_set_mem(shared_mem + sizeof(uint32_t), size, key, value);
	if (ret < 0) {
		err_code = ret;
		goto cleanup;
	} else {
		((uint32_t *) shared_mem)[0] = ret;
	}
	
	err_code = 0;

  cleanup:
	cfg_detach(shared_mem);
  cleanup_lock:
	cfg_unlock();

	return err_code;
}

int cfg_commit() {
	void *shared_mem = NULL;
	int err_code;
	uint32_t size;

	if (cfg_lock() != 0) {
		return -1;
	}

	shared_mem = cfg_attach();
	if (shared_mem == NULL) {
		err_code = -1;
		goto cleanup;
	}

	size = ((uint32_t *) shared_mem)[0] + sizeof(uint32_t);

	err_code = flash(shared_mem, size, CONFIG_MTD_DEVICE);

  cleanup:
	if (shared_mem != NULL) {
		cfg_detach(shared_mem);
	}
	cfg_unlock();

	return err_code;
}

static int cfg_rm_mem(char *shared_mem, uint32_t size, char *key) {
	char *ptr;
	int len_key, len_ptr;
	int len_curr;

	if (key == NULL)
		return -1;
	
	len_key = strlen(key);

	ptr = shared_mem;
	len_ptr = 0;

	/* empty config, do_nothing */
	if (size == 0) {
		return 0;
	}

	while (len_ptr < size) {
		len_curr = strlen(ptr);
		if (len_curr < (len_key + 1) || ptr[len_key] != '=' || memcmp(key, ptr, len_key) != 0) {	/* too small or no match */
			len_ptr += len_curr + 1;
			ptr += len_curr + 1;
			continue;
		}

		memmove(ptr, &ptr[len_curr + 1], size - len_curr);
		size -= len_curr + 1;
		return size;
	}

	/* not found */
	return -1;
}


int cfg_rm(char *key) {
	char *shared_mem;
	uint32_t size;
	int ret;;

	if (key == NULL)
		return -1;
	
	if (cfg_lock() == -1) {
		return -1;
	}

	if ((shared_mem = (char *) cfg_attach()) == NULL) {
		ret = -1;
		goto cleanup_lock;
	}
	
	size = ((uint32_t *) shared_mem)[0];

	ret = cfg_rm_mem(shared_mem+sizeof(uint32_t), size, key);
	if (ret >= 0) {
		((uint32_t *) shared_mem)[0] = ret;
	}
	
	cfg_detach(shared_mem);
  cleanup_lock:
	cfg_unlock();

	return ret;
}

static int cfg_dump_mem(FILE *f, char *shared_mem, uint32_t size) {
	uint32_t len = 0;
	char *ptr=shared_mem;
	
	while (len < size) {
		int l = fprintf(f, "%s\n", ptr);
		len += l;
		ptr += l;
	}
	
	return 0;
}

int cfg_dump(FILE * f) {
	void *shared_mem;
	char *ptr;
	uint32_t size;
	
	cfg_lock();
	if ((shared_mem = cfg_attach()) == (void *) -1) {
		printf("couldn't attach to shared mem\n");
		return 1;
	}

	size = ((uint32_t *) shared_mem)[0];
	fprintf(f, "size:%d\n", size);
	ptr = (char *) shared_mem + sizeof(uint32_t);

	cfg_dump_mem(f, ptr, size);

	cfg_detach(shared_mem);
	cfg_unlock();

	return 0;
}


static char *cfg_get_mem(char *shared_mem, uint32_t size, char *key) {
	char *ptr;
	int len_key, len_ptr;
	char *ret_val;
	int len_curr;
	
	if (key == NULL) {
		return NULL;
	}
	
	len_key = strlen(key);

	ptr = shared_mem;
	len_ptr = 0;

	/* empty config, do_nothing */
	if (size == 0) {
		return NULL;
	}

	while (len_ptr < size) {
		len_curr = strlen(ptr);
		if (len_curr < (len_key + 1) || ptr[len_key] != '=' || memcmp(key, ptr, len_key) != 0) {	/* too small or no match */
			len_ptr += len_curr + 1;
			ptr += len_curr + 1;
			continue;
		}

		ret_val = (char *) malloc(len_curr - len_key);
		strcpy(ret_val, &ptr[len_key + 1]);
		return ret_val;
	}

	/* key not found */
	return NULL;
}

char *cfg_get(char *key) {
	char *shared_mem;
	uint32_t size;
	char *ret_val;
	
	if (key == NULL) {
		return NULL;
	}
	

	if (cfg_lock() == -1) {
		return NULL;
	}

	if ((shared_mem = (char *) cfg_attach()) == NULL) {
		ret_val = NULL;
		goto cleanup_lock;
	}
	
	size = ((uint32_t *) shared_mem)[0];
	ret_val = cfg_get_mem(shared_mem, size, key);
	
	cfg_detach(shared_mem);
  cleanup_lock:
	cfg_unlock();

	return ret_val;

}

int check_mem(char *mem, int size) {
	int len_ptr = 0;
	char *ptr = mem;
	
	while (len_ptr < size) {
			char *idx;
			idx = memchr(ptr, 0, size-len_ptr);
			if (idx == NULL) {
				fprintf(stderr, "configuration not consistent at offset 0x%x\n", len_ptr+4);
				return -1;
			}
			
			len_ptr += idx-ptr+1;
			ptr = idx+1;
		}
	
	return 0;
}

int cfg_check(void) {
	char *shared_mem, *ptr;
	uint32_t size;
	int len_ptr;
	int ret_val;
	
	if (cfg_lock() == -1) {
		return 1;
	}

	if ((shared_mem = (char *) cfg_attach()) == NULL) {
		ret_val = 1;
		goto cleanup_lock;
	}
	
	size = ((uint32_t *) shared_mem)[0];
	ptr = shared_mem + sizeof(uint32_t);
	len_ptr = 0;

	/* empty config, nothing to check */
	if (size == 0) {
		ret_val = 0;
		goto cleanup;
	}
	
	if (size > CONFIG_SIZE-sizeof(uint32_t)) {
		ret_val = 1;
		goto cleanup;
	}
	
	ret_val = check_mem(ptr, size);

cleanup:
	cfg_detach(shared_mem);
cleanup_lock:
	cfg_unlock();

	return ret_val;
}

int cfg_default(void) {
	if (cfg_init_from_file(CONFIG_DEFAULT)) {
		return -1;		
	}
	return cfg_commit();
}

int cfg_static_try_update(void) {
	uint32_t size = 0;
	char *part, *data;
	int fd_mtd;
		
	fd_mtd = open(CONFIG_MNFT_PART, O_RDONLY);
	if (fd_mtd == -1) {
		return -1;
	}
	
	part = alloca(CONFIG_MNFT_PART_SIZE);
		
	/* FIXME: should check for errors and short read here */
	if (read(fd_mtd, part, CONFIG_MNFT_PART_SIZE) != CONFIG_MNFT_PART_SIZE) {
		return -1;
	}
	close(fd_mtd);
	
	/* go to middle of block size, again this is not so pretty */
	data = part + CONFIG_MNFT_PART_OFFSET;
		
	/* check for magic */
	if (*((uint32_t *) data) != 0xBABE) {
		log_msg(LOG_NOTICE, "magic not found");
	
		/* check whether we have old version */
		if (part[CONFIG_MNFT_PART_SIZE-2] != (char) 0xFF) {
			char *serial = &part[CONFIG_MNFT_PART_SIZE-2-part[CONFIG_MNFT_PART_SIZE-2]];
			int hardware_version = part[CONFIG_MNFT_PART_SIZE-1];
			size += 1 + sprintf(&part[CONFIG_MNFT_PART_OFFSET+2*sizeof(uint32_t)], "serial=%s", serial);
			size += 1 + sprintf(&part[CONFIG_MNFT_PART_OFFSET+2*sizeof(uint32_t)+size], "hardware-version=%x", hardware_version);
			*(uint32_t *) (part + CONFIG_MNFT_PART_OFFSET) = 0xBABE;
			*(uint32_t *) (part + CONFIG_MNFT_PART_OFFSET+sizeof(uint32_t)) = size;
		} else {
			log_msg(LOG_NOTICE, "no previous version found either");
			memset(data, 0, CONFIG_MNFT_DATA_SIZE);
			*((uint32_t *) data) = 0xBABE;
			size = 0;
		}

		flash(part, CONFIG_MNFT_PART_SIZE, CONFIG_MNFT_PART);
	}
	
	return 0;
}

static int cfg_static_init(char **data, char **part) {
	int fd_mtd;
	int size;
	
	fd_mtd = open(CONFIG_MNFT_PART, O_RDONLY);
	if (fd_mtd == -1) {
		return -1;
	}
	
	/* FIXME: should check for errors and short read here */
	if (read(fd_mtd, *part, CONFIG_MNFT_PART_SIZE) != CONFIG_MNFT_PART_SIZE) {
		close(fd_mtd);
		return -1;
	}
	
	/* go to middle of block size, again this is not so pretty */
	*data = *part + CONFIG_MNFT_PART_OFFSET;
	
	/* check for magic */
	size = *(uint32_t *) (*data + sizeof(uint32_t));

	if (*((uint32_t *) *data) != 0xBABE || size > CONFIG_MNFT_DATA_SIZE) {
		log_msg(LOG_ERR, "no magic or wrong size, shouldn't happen");
		memset(*data, 0, CONFIG_MNFT_DATA_SIZE);
		*((uint32_t *) *data) = 0xBABE;
		size = 0;
	}

	*data += sizeof(uint32_t)+sizeof(uint32_t);
	
	close(fd_mtd);
	return size;
}

 char *cfg_static_get(char *key) {
	char *data, *part;
	int size;
	char *val;
	
	part = alloca(CONFIG_MNFT_PART_SIZE);
	
	size = cfg_static_init(&data, &part);
	if (size <= 0) {
		return NULL;
	}
	
	val = cfg_get_mem(data, size, key);
	
	return val;
}

int cfg_static_rm(char *key) {
	char *data, *part;
	int size;
	int ret;
	
	part = alloca(CONFIG_MNFT_PART_SIZE);
	
	size = cfg_static_init(&data, &part);
	if (size < 0) {
		return -1;
	}
	
	ret = cfg_rm_mem(data, size, key);
	if (ret < 0)
		goto cleanup;
	
	data -= sizeof(uint32_t);
	*(uint32_t *) data = ret;
	flash(part, CONFIG_MNFT_PART_SIZE, CONFIG_MNFT_PART);

cleanup:
	return ret;
}

int cfg_static_set(char *key, char* value) {
	char *data, *part;
	int size;
	int ret;
	
	part = alloca(CONFIG_MNFT_PART_SIZE);
	
	size = cfg_static_init(&data, &part);
	if (size < 0) {
		return -1;
	}
	
	ret = cfg_set_mem(data, size, key, value);
	if (ret < 0) {
		goto cleanup;
	}
	
	data -= sizeof(uint32_t);
	*(uint32_t *) data = ret;
	data -=  sizeof(uint32_t);
	flash(part, CONFIG_MNFT_PART_SIZE, CONFIG_MNFT_PART);
	
cleanup:
	return ret;	
	
}

int cfg_set_mac(char *mac) {
	char *data, *part;
	int size;		
	part = alloca(CONFIG_MNFT_PART_SIZE);
		
	size = cfg_static_init(&data, &part);
	if (size < 0) {
		return -1;
	}
	if (mac != NULL && is_mac(mac)) {
		part[4] = (char) strtol(mac, NULL, 16);
		part[5] = (char) strtol(mac+3, NULL, 16);
		part[6] = (char) strtol(mac+6, NULL, 16);
		part[7] = (char) strtol(mac+9, NULL, 16);
		part[8] = (char) strtol(mac+12, NULL, 16);
		part[9] = (char) strtol(mac+15, NULL, 16);
		flash(part, CONFIG_MNFT_PART_SIZE, CONFIG_MNFT_PART);
		return 0;
	} else {
		return -1;
	}
}

int cfg_static_show(FILE *f) {
	char *data, *part;
	int size;		
	part = alloca(CONFIG_MNFT_PART_SIZE);
		
	size = cfg_static_init(&data, &part);
	if (size < 0) {
		return -1;
	}
	
	fprintf(f, "(size,magic): (%u,%x)\n", ((uint32_t*) part)[1], ((uint32_t*) part)[0]);
	
	cfg_dump_mem(f, data, size);

	return 0;

}

char *cfg_get_mac(void) {
	char *data, *part;
	int size;
	char *mac;
	
	part = alloca(CONFIG_MNFT_PART_SIZE);
		
	size = cfg_static_init(&data, &part);
	if (size < 0) {
		return NULL;
	}
	mac = malloc(sizeof(char)*19);
	snprintf(mac, 19, "%02x:%02x:%02x:%02x:%02x:%02x", part[4], part[5], part[6], part[7], part[8], part[9]); 
	return mac;
}
