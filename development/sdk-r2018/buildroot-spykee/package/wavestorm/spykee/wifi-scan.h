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

/* $Id: wifi-scan.h 1825 2008-03-24 15:14:10Z bagland $ */
#ifndef WIFISCAN_H_
#define WIFISCAN_H_

struct wifi_scan {
	char *bssid;				/* the mac addresse of the ap */
	char *ssid;					/* */
	int channel;				/* >0 */
	int signal;					/* < 0 */
	int flags;					/* adhoc/infra/wep/wpa/...   */
	struct wifi_scan *next;
};

/* flags */
/* 0 means infra & no security */
#define WS_MODE_ADHOC      (1<<0)
#define WS_SEC_WEP         (1<<1)
#define WS_SEC_WPA_PSK     (1<<2)
#define WS_SEC_WPA2_PSK    (1<<3)
#define WS_SEC_WPA2_EAP    (1<<4)
#define WS_SEC_WPA_EAP     (1<<5)


int wifi_free_scan(struct wifi_scan *wifi_list);

/* return chained list of wifi networks or NULL in case of error */
struct wifi_scan *wifi_get_networks(void);

#endif							/*WIFISCAN_H_ */
