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

/* $Id: wifi-scan.c 1825 2008-03-24 15:14:10Z bagland $ */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "wifi-scan.h"

int main(void) {
	struct wifi_scan *ws, *iter;

	ws = iter = wifi_get_networks();

	while (iter != NULL) {
		printf("%s %s %d %d %d\n", iter->bssid, iter->ssid, iter->signal, iter->flags, iter->channel);
		iter = iter->next;
	}

	wifi_free_scan(ws);

	return 0;
}
