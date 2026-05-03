
/*
 * Copyright (c) 2006 by Marvell International Ltd.
 * 
 * If you received this File from Marvell, you may opt to use, redistribute 
 * and/or modify this File in accordance with the terms and conditions of the 
 * General Public License Version 2, June 1991 (the “GPL License?, a copy of 
 * which is available along with the File in the license.txt file or by writing 
 * to the Free Software Foundation, Inc., 59 Temple Place, Suite 330, Boston, 
 * MA 02111-1307 or on the worldwide web at http://www.gnu.org/licenses/gpl.txt. 
 *
 * THE FILE IS DISTRIBUTED AS-IS, WITHOUT WARRANTY OF ANY KIND, AND THE IMPLIED 
 * WARRANTIES OF MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE ARE 
 * EXPRESSLY DISCLAIMED. The GPL License provides additional details about 
 * this warranty disclaimer.
 */
#ifndef DRIVER_MARVELL_H
#define DRIVER_MARVELL_H

#include "driver.h"

#define MAX_STATION_SCAN 50
#define MAX_SCAN_CHANNELS 32

/* domain code info */
#define DOMAIN_CODE_FCC     0x10
#define DOMAIN_CODE_IC      0x20
#define DOMAIN_CODE_ETSI    0x30
#define DOMAIN_CODE_SPAIN   0x31
#define DOMAIN_CODE_FRANCE  0x32
#define DOMAIN_CODE_MKK     0x40

typedef enum
{
    CLIENT_MODE_B,
    CLIENT_MODE_G,
    CLIENT_MODE_BG,
    CLIENT_MODE_A,
    CLIENT_MODE_AUTO,
} CLIENT_MODE;

typedef struct _API_SCANCMD
{
   u16   ScanType;
   u16   ScanChanTime;
   u8    ChanList[MAX_SCAN_CHANNELS+1];
} API_SCANCMD;

#define   SCANTYPE_ACTIVE    0
#define   SCANTYPE_PASSIVE  1

typedef struct _MRVL_SCAN_ENTRY
{
    unsigned int dirty;
    unsigned int time_stamp;
    struct wpa_scan_result result;
    unsigned char channel;
    unsigned char band;
    unsigned char adhoc;
    unsigned short bcn_period;
    unsigned short dtim_period;
    unsigned char wepEnabled;
    unsigned char wpaEnabled;
    unsigned char wpa2Enabled;
    unsigned char wmmEnabled;
    unsigned char uapsdEnabled;
#ifdef AUTOLINK
    unsigned char autolinkEnabled;
#endif
} MRVL_SCAN_ENTRY;

/*
 * Data structure used for background scan:
 * scan_type: 0 - passive; 1 - active. Currently only active scan is supported.
 * ssid_type: 0 - broadcast; 1 - specified SSID. 1 is recommended for roaming.
 * scan_period: Adaptively changed scan interval.
 * chan_time: the time stayed at each channel during scanning (ms).
 * min_period: Minimum allowed scan interval (ms)
 * max_period: Maximum allowed scan interval (ms)
 * aging_time: Aging time to remove AP entry from scan table (s). 0 means no aging.
 * scan_list: List of channels to be scanned. Maximum 32 channels.
 *            If channel number is 0, it indicates end of list.
 */
typedef struct _mrvl_bgs_t {
    int scan_type;
    int ssid_type;
    int scan_period;
    int chan_time;
    int min_period;
    int max_period;
    int aging_time;
    unsigned char scan_list[MAX_SCAN_CHANNELS + 1];
} MRVL_BGS_T;

#endif /* DRIVER_MARVELL_H */
