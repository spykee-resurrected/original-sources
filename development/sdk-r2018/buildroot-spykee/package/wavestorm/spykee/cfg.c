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

#include "cfg.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "log.h"


int main(int argc, char *argv[]) {
	char *val;

	if (argc < 2) {
		goto usage;
	}

	/* pour certaines fonctions dans libflash ... */
	log_init(LOG_STDERR, "cfg");
	
	if (strcmp("get", argv[1]) == 0) {
		if (argc != 3) {
			goto usage;
		}
		if ((val = cfg_get(argv[2])) != NULL) {
			fprintf(stdout, "%s\n", val);
			free(val);
			return 1;
		} else {
			fprintf(stderr, "%s not found\n", argv[2]);
			return 1;
		}
	} else if (strcmp("rm", argv[1]) == 0) {
		if (argc != 3) {
			goto usage;
		}
		if (cfg_rm(argv[2]) < 0) {
			fprintf(stderr, "cfg: rm\n");
			return 1;
		}
	} else if (strcmp("set", argv[1]) == 0) {
		if (argc != 4) {
			goto usage;
		}
		if (cfg_set(argv[2], argv[3]) < 0) {
			fprintf(stderr, "cfg: set\n");
			return 1;
		}
	} else if (strcmp("show", argv[1]) == 0) {
		if (cfg_dump(stdout) < 0) {
			fprintf(stderr, "cfg: show\n");
			return 1;
		}
	} else if (strcmp("init", argv[1]) == 0) {
		if (cfg_init() < 0) {
			fprintf(stderr, "cfg: init\n");
			return 1;
		}
	} else if (strcmp("commit", argv[1]) == 0) {
		if (cfg_commit() < 0) {
			fprintf(stderr, "cfg: commit\n");
			return 1;
		}
	} else if (strcmp("default", argv[1]) == 0) {
		if (cfg_default() < 0) {
			fprintf(stderr, "cfg: default\n");
			return 1;
		}
	} else if (strcmp("check", argv[1]) == 0) {
		if (cfg_check() < 0) {
			fprintf(stderr, "cfg: check\n");
			return 1;
		}	
	} else if (strcmp("static_get", argv[1]) == 0) {
		if (argc != 3) {
			goto usage;
		}
		if ((val = cfg_static_get(argv[2])) != NULL) {
			fprintf(stdout, "%s\n", val);
			free(val);
			return 1;
		} else {
			fprintf(stderr, "%s not found\n", argv[2]);
			return 1;
		}
	} else if (strcmp("static_rm", argv[1]) == 0) {
		if (argc != 3) {
			goto usage;
		}
		if (cfg_static_rm(argv[2]) < 0) {
			fprintf(stderr, "cfg: static_rm\n");
			return 1;
		}
	} else if (strcmp("static_set", argv[1]) == 0) {
		if (argc != 4) {
			goto usage;
		}
		if (cfg_static_set(argv[2], argv[3]) < 0) {
			fprintf(stderr, "cfg: static_set\n");
			return 1;
		}
	} else if (strcmp("static_try_update", argv[1]) == 0) {
		if (cfg_static_try_update() < 0) {
			fprintf(stderr, "cfg: try_update\n");
			return 1;
		}
	} else if (strcmp("set_mac", argv[1]) == 0) {
		if (argc != 3) {
			goto usage;
		}
		if (cfg_set_mac(argv[2]) < 0) {
			fprintf(stderr, "cfg: set_mac\n");
			return 1;
		}
	} else if (strcmp("static_show", argv[1]) == 0) {
		if (cfg_static_show(stdout) < 0) {
			fprintf(stderr, "cfg: static_show\n");
			return 1;
		}
	} else if (strcmp("get_mac", argv[1]) == 0) {
		if (argc != 2) {
			goto usage;
		}
		if ((val = cfg_get_mac()) != NULL) {
			fprintf(stdout, "%s\n", val);
			free(val);
			return 1;
		} else {
			fprintf(stderr, "mac not found\n");
			return 1;
		}
	} else {
		goto usage;
	}

	return 0;

usage:
	fprintf(stderr, "cfg get key\n"
	                "cfg rm key\n"
	                "cfg set key value\n" 
					"cfg show\n"
					"cfg init\n"
					"cfg commit\n"
					"cfg default\n");

	return 1;
}
