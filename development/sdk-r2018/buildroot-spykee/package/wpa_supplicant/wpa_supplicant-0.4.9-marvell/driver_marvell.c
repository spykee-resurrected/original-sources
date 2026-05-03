/*
 * WPA Supplicant - driver interaction with generic Linux Wireless Extensions
 * Copyright (c) 2003-2006, Jouni Malinen <jkmaline@cc.hut.fi>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * Alternatively, this software may be distributed under the terms of BSD
 * license.
 *
 * See README and COPYING for more details.
 *
 * This file implements a driver interface for the Linux Wireless Extensions.
 * When used with WE-18 or newer, this interface can be used as-is with number
 * of drivers. In addition to this, some of the common functions in this file
 * can be used by other driver interface implementations that use generic WE
 * ioctls, but require private ioctls for some of the functionality.
 */

#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <sys/ioctl.h>
#include <errno.h>
#include <net/if_arp.h>
#include <syslog.h>

#include "linux/wireless.h"

#include "common.h"
#include "driver.h"
#include "l2_packet.h"
#include "eloop.h"
#include "wpa_supplicant.h"
#include "priv_netlink.h"
#include "wpa.h"
#include "config_ssid.h"
#include "wpa_i.h"

#include "wpa_supplicant_i.h"
#include "config.h"

#include "eap_defs.h"
#include "eap_wps.h"

#include "marvell_wext.h"
#include "driver_marvell.h"

struct pbc_button {
	struct pbc_button *next;
};
    
struct wpa_driver_marvell_data {
    void *ctx;
    int event_sock;
    int ioctl_sock;
    char ifname[IFNAMSIZ + 1];
    int ifindex;
    int ifindex2;
    u8 *assoc_req_ies;
    size_t assoc_req_ies_len;
    u8 *assoc_resp_ies;
    size_t assoc_resp_ies_len;
    struct wpa_driver_capa capa;
    int has_capability;
    int we_version_compiled;

    /* for set_auth_alg fallback */
    int use_crypt;
    int auth_alg_fallback;

    /* WPS */
    int pbc_mode;
    struct pbc_button *pbc_head;
    struct pbc_button *pbc_tail;
    struct wpa_blacklist *pin_blacklist;
};

int pbc_done=0;

u16  domain_code;
u8 domain_index;
u8 sta_band;
u8 default_chan_list[MAX_SCAN_CHANNELS+1];
u8 default_total_channels;
int roam_rssi_delta = 0;

/* for power management */
u8 consecutive_scan_times=0;
int radio_sleep_time; /* in second */

extern u8 *wps_add_attrib(u8 *msg, u16 attribType, u8 *attribData, u16 attribLen);

static u8 IEEERegionChannel[][MAX_SCAN_CHANNELS] = {
	{ 1, 4, 7,10, 2, 5, 8,11, 3, 6, 9,									//USA FCC b/g
	 36,40,44,48,52,56,60,64,149,153,157,161,165,						//		  11a
	  0,0,0,0,0,0,0,0},
	{ 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,									//Canada IC b/g
	 36,40,44,48,52,56,60,64,149,153,157,161,165,						//		    11a
	  0,0,0,0,0,0,0,0},
	{ 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,							//Europe ETSI b/g
	 36,40,44,48,52,56,60,64,											//		      11a
	 100,104,108,112,116,120,124,128,132,136,140},
	{10,11,																//Spain b/g
	 36,40,44,48,52,56,60,64,											//		11a TODO
	 100,104,108,112,116,120,124,128,132,136,140,0,0,0,0,0,0,0,0,0,0,0},
	{10,11,12,13,														//France b/g
	 36,40,44,48,52,56,60,64,											//		 11a TODO
	 100,104,108,112,116,120,124,128,132,136,140,0,0,0,0,0,0,0,0,0},
	{ 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13, 14,						//Japan MKK b/g
	 34,38,42,46,														//		    11a TODO
	 0,0,0,0,0,0,0,0,0,0,0,0,0,0} };

static int wpa_driver_marvell_flush_pmkid(void *priv);
static int wpa_driver_marvell_get_range(void *priv);
static void wpa_driver_marvell_scan_timeout(void *eloop_ctx, void *timeout_ctx);
static int wpa_driver_marvell_set_mode(void *priv, int mode);
static int wpa_driver_marvell_alternative_ifindex(struct wpa_driver_marvell_data *drv, const char *ifname);

int iwpriv_ioctl(struct wpa_driver_marvell_data *drv, int cmd, int subcmd, void *buf, int len)
{
    struct iwreq iwrq;
    struct ifreq *req = (struct ifreq *)&iwrq;
    int rc=0;

    memset(&iwrq, 0, sizeof(iwrq));
    strncpy(iwrq.ifr_name, drv->ifname, IFNAMSIZ);

    switch (cmd) {
        case WC_IOCTL_SETNONE_GETONEINT:
            req->ifr_data = subcmd;
            break;

        case WC_IOCTL_SETONEINT_GETNONE:
            req->ifr_data = subcmd;
            *(int *)(iwrq.u.name + 4) = *(int *)buf;
            break;
            
        default:
            iwrq.u.data.flags = subcmd;
            iwrq.u.data.pointer = (caddr_t) buf;
            iwrq.u.data.length = len;
            break;
    }
    
    rc = ioctl(drv->ioctl_sock, cmd, &iwrq);

    switch (cmd) {
        case WC_IOCTL_SETNONE_GETONEINT:
            if (rc==0)
                *(int *)buf = *(int *)(iwrq.u.name);
            break;

        case WC_IOCTL_SETNONE_GET128CHAR:
            if (rc==0)
                memcpy(buf, iwrq.u.data.pointer, iwrq.u.data.length);
            break;
            
        default:
            break;
    }
    return rc;
}

u8 wpa_driver_marvell_domain_get_channel_list(u8 *chanList)
{
    u8 min, max, i, num; 

    if (sta_band == CLIENT_MODE_A)
    {
        min = 36;
        max = 165;
    }
    else if (sta_band == CLIENT_MODE_AUTO)
    {
        min = 1;
        max = 165;
    }
    else
    {
        min = 1;
        max = 13;
    }

    num = 0;
    for (i = 0; i < MAX_SCAN_CHANNELS; i++)
    {
        if ((IEEERegionChannel[domain_index][i] >= min) && 
            (IEEERegionChannel[domain_index][i] <= max))
        { 
            chanList[num++] = IEEERegionChannel[domain_index][i];
        }
    }
    chanList[num]=0;
    
    return num;
}

int wpa_driver_marvell_domain_validate_channel(u8 ch)
{
    u8 i;

    for (i = 0; i < default_total_channels; i++)
    {
        if (ch == default_chan_list[i])
        {
            return 1;
        }
    }
    return 0;
}

int wpa_driver_marvell_get_domain_code(void *priv, int *domain)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    
    if (iwpriv_ioctl(drv, WC_IOCTL_SETNONE_GETONEINT, 
        WC_PARAM_GET_DOMAIN, domain, sizeof(int)) < 0)
    {
        wpa_printf(MSG_DEBUG, "%s: Couldn't get domain code!", __FUNCTION__);
        return -1;
    }
    return 0;
}

int wpa_driver_marvell_set_domain_code(void *priv, int domain)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;

    wpa_printf(MSG_DEBUG, "%s: set domain code to 0x%x", __FUNCTION__, domain);
        
    if (iwpriv_ioctl(drv, WC_IOCTL_SETONEINT_GETNONE, 
                WC_PARAM_SET_DOMAIN, &domain, sizeof(int)) < 0)
    {
        wpa_printf(MSG_INFO, "%s: Set domain code failed!", __FUNCTION__);
        return -1;
    }
    return 0;
}

int wpa_driver_marvell_get_band(void *priv, int *band)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    
    if (iwpriv_ioctl(drv, WC_IOCTL_SETNONE_GETONEINT, 
        WC_PARAM_GET_BAND, band, sizeof(int)) < 0)
    {
        wpa_printf(MSG_DEBUG, "%s: Couldn't get band!", __FUNCTION__);
        return -1;
    }
    return 0;
}

int wpa_driver_marvell_set_band(void *priv, int band)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;

    wpa_printf(MSG_DEBUG, "%s: set band to 0x%x", __FUNCTION__, band);
        
    if (iwpriv_ioctl(drv, WC_IOCTL_SETONEINT_GETNONE, 
                WC_PARAM_SET_BAND, &band, sizeof(int)) < 0)
    {
        wpa_printf(MSG_INFO, "%s: Set band failed!", __FUNCTION__);
        return -1;
    }
    return 0;
}

int wpa_driver_marvell_get_rssi_trigger(void *priv, int *rssi_trig)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    
    if (iwpriv_ioctl(drv, WC_IOCTL_SETNONE_GETONEINT, 
        WC_PARAM_GET_RSSI_TRIGGER, rssi_trig, sizeof(int)) < 0)
    {
        wpa_printf(MSG_DEBUG, "%s: Couldn't get RSSI trigger!", __FUNCTION__);
        return -1;
    }
    return 0;
}

    
int wpa_driver_marvell_set_WPASupplicant_enable(void *priv, int enable)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;

    wpa_printf(MSG_DEBUG, "%s: set WPA supplicant enable to %d", __FUNCTION__, enable);
        
    if (iwpriv_ioctl(drv, WC_IOCTL_SETONEINT_GETNONE, 
                WC_PARAM_SET_WPASUPPLICANT, &enable, sizeof(int)) < 0)
    {
        wpa_printf(MSG_INFO, "%s: Set WPA Supplicant Enable failed!", __FUNCTION__);
        return -1;
    }
    return 0;
}

#ifdef AUTOLINK
int wpa_driver_marvell_set_autolink_enable(void *priv, int ALEnable)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    
    if (iwpriv_ioctl(drv, WC_IOCTL_SETONEINT_GETNONE, 
                WC_PARAM_AUTOLINK_SET_ENABLE, &ALEnable, sizeof(int)) < 0)
    {
        wpa_printf(MSG_INFO, "%s: Set AUTOLINK Enable failed!", __FUNCTION__);
        return -1;
    }
    return 0;
}

int wpa_driver_marvell_set_autolink_secmode(void *priv, int ALSecMode)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    
    if (iwpriv_ioctl(drv, WC_IOCTL_SETONEINT_GETNONE, 
            WC_PARAM_AUTOLINK_SET_SECURITY_MODE, &ALSecMode, sizeof(int)) < 0)
    {
        wpa_printf(MSG_INFO, "%s: Set AUTOLINK security mode failed!", __FUNCTION__);
        return -1;
    }
    return 0;
}

int wpa_driver_marvell_set_autolink_ontime(void *priv, int ALOnTime)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    
    if (iwpriv_ioctl(drv, WC_IOCTL_SETONEINT_GETNONE, 
            WC_PARAM_AUTOLINK_SET_TIME, &ALOnTime, sizeof(int)) < 0)
    {
        wpa_printf(MSG_INFO, "%s: Set AUTOLINK time failed!", __FUNCTION__);
        return -1;
    }
    return 0;
}

int wpa_driver_marvell_start_autolink(void *priv)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    
    if (iwpriv_ioctl(drv, WC_IOCTL_SETNONE_GETNONE, WC_PARAM_AUTOLINK_START, NULL, 0) < 0)
    {
        wpa_printf(MSG_INFO, "%s: Start AUTOLINK failed!", __FUNCTION__);
        return -1;
    }
    return 0;
}

int wpa_driver_marvell_get_autolink_status(void *priv, int *pALStatus)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    
    if (iwpriv_ioctl(drv, WC_IOCTL_SETNONE_GETONEINT, 
        WC_PARAM_AUTOLINK_GET_STATUS, pALStatus, sizeof(int)) < 0)
    {
        wpa_printf(MSG_DEBUG, "%s: Couldn't get AUTOLINK status!", __FUNCTION__);
        return -1;
    }
    return 0;
}
#endif /* AUTOLINK */

int wpa_driver_marvell_set_bgs_config(void *priv, void *cfg)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    MRVL_BGS_T *bgs = (MRVL_BGS_T *)cfg;

    bgs->scan_type = SCANTYPE_ACTIVE;
    bgs->ssid_type = 1; /* 1: use current SSID; 0: use broadcase SSID */
    bgs->chan_time = 6;
    bgs->min_period = 300;
    bgs->max_period = 300;
    bgs->aging_time = 60;

    memset(&bgs->scan_list[0], 0, MAX_SCAN_CHANNELS+1);
    if (wpa_driver_marvell_domain_get_channel_list(bgs->scan_list) == 0)
    {
        wpa_printf(MSG_INFO, "%s: no channel list to be scanned", __FUNCTION__);
        return -1;
    }
        
    if (iwpriv_ioctl(drv, WC_IOCTL_SET2K_GET2K, WC_PARAM_SET_BGS_CONFIG, bgs, sizeof(MRVL_BGS_T)) < 0)
    {
        wpa_printf(MSG_INFO, "%s: Set background scan configuration failed!", __FUNCTION__);
        return -1;
    }
    return 0;
}

int wpa_driver_marvell_get_bgs_config(void *priv, void *cfg)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;

    if (iwpriv_ioctl(drv, WC_IOCTL_SET2K_GET2K, WC_PARAM_GET_BGS_CONFIG, cfg, sizeof(MRVL_BGS_T)) < 0)
    {
        wpa_printf(MSG_INFO, "%s: Get background scan configuration failed!", __FUNCTION__);
        return -1;
    }
    return 0;
}

int wpa_driver_marvell_set_radio_on(void *priv)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    
    if (iwpriv_ioctl(drv, WC_IOCTL_SETNONE_GETNONE, WC_PARAM_RADIOON, NULL, 0) < 0)
    {
        syslog(LOG_INFO, "Failed to power on radio.\n");
        wpa_printf(MSG_DEBUG, "Failed to power on radio.");
        return -1;
    }
    return 0;
}

int wpa_driver_marvell_set_radio_off(void *priv)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    
    if (iwpriv_ioctl(drv, WC_IOCTL_SETNONE_GETNONE, WC_PARAM_RADIOOFF, NULL, 0) < 0)
    {
        syslog(LOG_INFO, "Failed to power off radio.\n");
        wpa_printf(MSG_DEBUG, "Failed to power off radio.");
        return -1;
    }
    return 0;
}

   
static void wpa_driver_marvell_power_wakeup(void *eloop_ctx, void *timeout_ctx)
{
    struct wpa_supplicant *wpa_s = eloop_ctx;
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)wpa_s->drv_priv;

    syslog(LOG_INFO, "Powering up radio...\n");
    wpa_printf(MSG_DEBUG, "Powering up radio...");
    wpa_driver_marvell_set_radio_on(drv);
    wpa_supplicant_req_scan(wpa_s, 1, 0);
}

int wpa_driver_marvell_set_sleep_timer(void *priv, int sec)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    struct wpa_supplicant *wpa_s = (struct wpa_supplicant *)drv->ctx;

    wpa_printf(MSG_DEBUG, "%s: sec=%d", __FUNCTION__, sec);
    eloop_cancel_timeout(wpa_driver_marvell_power_wakeup, wpa_s, NULL);
    eloop_register_timeout(sec, 0, wpa_driver_marvell_power_wakeup, wpa_s, NULL);

    return 0;
}

int wpa_driver_marvell_wps_validate_session_overlap(void *priv, struct wpa_scan_result *results, int num, 
    struct wpa_ssid *group, struct wpa_ssid **wps_selected_ssid,  struct wpa_scan_result **wps_selected)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    struct wpa_supplicant *wpa_s = (struct wpa_supplicant *)drv->ctx;
    struct wpa_scan_result *bss;
    struct wpa_ssid *ssid;
    struct wpa_ie_data ie;
    int i, num_of_pbc_aps; /* num of APs which support PBC */
    
    PSIMPLE_CONFIG_TLV pTLV;
    u8 *last_byte;
    u16  AttributeType;   
    u16  DataLength;
    u8 push_button, selected_registrar;

    #if 0
if (is_wps_configured(wpa_s->conf->ssid))
    {
        pbc_done = 0;
        /* EAP-WPS */
        if (drv->pbc_mode==0)
        {
            if ((wpa_s->conf->ssid->pin) && memcmp(wpa_s->conf->ssid->pin, PBC_PIN, 8))
                return 0;  /* in PIN mode */
            if (wpa_s->conf->ssid->pin == 0)
            {
                wpa_printf(MSG_DEBUG, "%s: not yet push botton.", __FUNCTION__);
                return -1;  /* in PBC mode, but not push botton yet. */
             }
        }
        /* here: push botton is triggered. */
    }
    else
#endif
    {
        /* other than EAP-WPS, do nothing */
        return 0;
    }
    
    for (ssid = group; ssid; ssid = ssid->pnext)
    {
        if (ssid->disabled)
            continue;
            
        num_of_pbc_aps=0;
        for (i=0; i<num; i++)
        {
            bss = &results[i];
            push_button=0;
            selected_registrar=0;
            if (bss->wps_ie_len > 0)
            {
                pTLV = (PSIMPLE_CONFIG_TLV)(bss->wps_ie + 6);  /* 2 + 4-byte WPS OUI */
                last_byte = bss->wps_ie + bss->wps_ie_len;
                wpa_printf(MSG_DEBUG, "WPS IE len=%d\n", bss->wps_ie_len);
                while ((u32)pTLV < (u32)last_byte)
                {
                    wpa_printf(MSG_DEBUG, "pTLV=0x%x, last_byte=0x%x\n", (u32)pTLV, (u32)last_byte);
                    GET_ATTRIBUTE(pTLV, AttributeType);
                    GET_LENGTH(pTLV, DataLength);
                    wpa_printf(MSG_DEBUG, "WPS: AttributeType=0x%x, DataLength=0x%x, DATA[0]=0x%x, DATA[1]=0x%x", 
                        AttributeType, DataLength, pTLV->DATA[0], pTLV->DATA[1]);
                    if ((AttributeType == SC_Device_Password_ID) && ((pTLV->DATA[0]==0x00) && pTLV->DATA[1]==0x04))
                        push_button=1;
                    if ((AttributeType == SC_Selected_Registrar) && (pTLV->DATA[0]==0x01))
                        selected_registrar=1;
                    if (push_button && selected_registrar)
                    {
                        syslog(LOG_INFO, "WPS: PBC AP found - "MACSTR"\n", MAC2STR(bss->bssid));
                        wpa_printf(MSG_DEBUG, "WPS: PBC AP found - "MACSTR, MAC2STR(bss->bssid));
                        num_of_pbc_aps++;
                        /* WPS-enabled (PBC) AP found */
                        *wps_selected = bss;
                        *wps_selected_ssid = ssid;
                        break;
                    }
                    pTLV = (PSIMPLE_CONFIG_TLV)((u8 *)pTLV + DataLength + 4);
                }
            }
            if (num_of_pbc_aps > 1)
            {
                syslog(LOG_INFO, " ===> PBC Session Overlap Error <===\n");
                wpa_printf(MSG_DEBUG, "%s: PBC Session Overlap Error!", __FUNCTION__);
                return -1;  /* multiple PBC sessions */
            }
        }
    }

    if (*wps_selected != NULL)
    {
        bss = *wps_selected;
        ssid = *wps_selected_ssid;
        if (bss->wpa_ie_len > 0)
        {
            if (wpa_parse_wpa_ie(bss->wpa_ie, bss->wpa_ie_len, &ie)) {
                wpa_printf(MSG_DEBUG, "%s: parse WPA IE failed", __FUNCTION__);
                return -1;
            }
            if (!(ie.key_mgmt & ssid->key_mgmt))
            {
                #if 0
if (is_wps_configured(ssid))
                {
                    wpa_printf(MSG_DEBUG, "WPS: eap_methods=0x%x, ie.key_mgmt=%x, ssid->key_mgmt=%x", 
                        *(u8 *)(ssid->eap_methods), ie.key_mgmt, ssid->key_mgmt);
#if 0
                    ssid->key_mgmt = ie.key_mgmt;   /* use AP's key mgmt while WPS */
#else
                    ssid->key_mgmt = WPA_KEY_MGMT_NONE;  /* comply with WPS spec v1.0g */
#endif
                    wpa_printf(MSG_DEBUG, "WPS: selected based on WPS IE");
                }
#endif
            }
        }
        else
        {
            /* open network */
            ssid->key_mgmt = WPA_KEY_MGMT_NONE;
        }
    }
    return 0;
}

struct wpa_blacklist * wps_pin_blacklist_get(void *priv, const u8 *bssid)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    struct wpa_blacklist *e;

    e = drv->pin_blacklist;
    while (e) {
        if (memcmp(e->bssid, bssid, ETH_ALEN) == 0)
            return e;
        e = e->next;
    }
    return NULL;
}

int wps_pin_blacklist_add(void *priv, const u8 *bssid)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    struct wpa_blacklist *e;

    e = wps_pin_blacklist_get(drv, bssid);
    if (e) {
        e->count++;
        wpa_printf(MSG_DEBUG, "BSSID " MACSTR " blacklist count incremented to %d", MAC2STR(bssid), e->count);
        return 0;
    }

    e = malloc(sizeof(*e));
    if (e == NULL)
        return -1;
    memset(e, 0, sizeof(*e));
    memcpy(e->bssid, bssid, ETH_ALEN);
    e->count = 1;
    e->next = drv->pin_blacklist;
    drv->pin_blacklist = e;
    wpa_printf(MSG_DEBUG, "Added BSSID " MACSTR " into WPS blacklist", MAC2STR(bssid));

    return 0;
}

void wps_pin_blacklist_clear(void *priv)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    struct wpa_blacklist *e, *prev;

    e = drv->pin_blacklist;
    drv->pin_blacklist = NULL;
    while (e) {
        prev = e;
        e = e->next;
        wpa_printf(MSG_DEBUG, "Removed BSSID " MACSTR " from WPS blacklist (clear)", MAC2STR(prev->bssid));
        free(prev);
    }
}

int wpa_driver_marvell_wps_auto_find_pin_ap(void *priv, struct wpa_ssid *ssid, struct wpa_scan_result *bss)
{
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)priv;
    struct wpa_ie_data ie;
    struct wpa_blacklist *e;
    int i;
    PSIMPLE_CONFIG_TLV pTLV;
    u8 *last_byte;
    u16  AttributeType;   
    u16  DataLength;
    u8 pin_activated, selected_registrar;

    /* For auto selection without SSID */
    /*if ((is_wps_configured(ssid) == 0) || (ssid->ssid_len > 0))
        return 0;*/

    if ((e = wps_pin_blacklist_get(drv, bss->bssid)) && (e->count >= 1)) {
        wpa_printf(MSG_DEBUG, "WPS PIN skip - blacklisted");
        return 0;
    }

    pin_activated=0;
    selected_registrar=0;
    if (bss->wps_ie_len > 0)
    {
        pTLV = (PSIMPLE_CONFIG_TLV)(bss->wps_ie + 6);  /* 2 + 4-byte WPS OUI */
        last_byte = bss->wps_ie + bss->wps_ie_len;
        wpa_printf(MSG_DEBUG, "WPS IE len=%d\n", bss->wps_ie_len);
        while ((u32)pTLV < (u32)last_byte)
        {
            wpa_printf(MSG_DEBUG, "pTLV=0x%x, last_byte=0x%x\n", (u32)pTLV, (u32)last_byte);
            GET_ATTRIBUTE(pTLV, AttributeType);
            GET_LENGTH(pTLV, DataLength);
            wpa_printf(MSG_DEBUG, "WPS: AttributeType=0x%x, DataLength=0x%x, DATA[0]=0x%x, DATA[1]=0x%x", 
                AttributeType, DataLength, pTLV->DATA[0], pTLV->DATA[1]);
            if ((AttributeType == SC_Device_Password_ID) && ((pTLV->DATA[0]==0x00) && pTLV->DATA[1]==0x00))
                pin_activated=1;
            if ((AttributeType == SC_Selected_Registrar) && (pTLV->DATA[0]==0x01))
                selected_registrar=1;
            if (pin_activated && selected_registrar)
            {
                syslog(LOG_INFO, "WPS: PIN AP auto found - "MACSTR"\n", MAC2STR(bss->bssid));
                wpa_printf(MSG_DEBUG, "WPS: PIN AP auto found - "MACSTR, MAC2STR(bss->bssid));
                /* WPS-enabled (PIN) AP auto found */
                return 1;
            }
            pTLV = (PSIMPLE_CONFIG_TLV)((u8 *)pTLV + DataLength + 4);
        }
    }
    return 0;
}
    
static void wpa_driver_marvell_wps_pbc_timeout(void *eloop_ctx, void *timeout_ctx)
{
    struct wpa_supplicant *wpa_s = eloop_ctx;
    struct wpa_driver_marvell_data *drv = (struct wpa_driver_marvell_data *)wpa_s->drv_priv;
    struct pbc_button *tmp;

    if (drv->pbc_head != NULL)
    {
        tmp = drv->pbc_head;
        drv->pbc_head = tmp->next;
        free(tmp);
    }
    if (pbc_done == 0)
    {
        /* not yet complete, indicate failure according to test plan 5.1.7 */
        wpa_printf(MSG_DEBUG, "WPS PBC timeout - FAIL.");
        syslog(LOG_INFO, " ===> WPS PBC timeout - FAIL <===");
    }

    if (drv->pbc_head == NULL)  /* last push button */
        drv->pbc_mode=0;
}

static int wpa_driver_marvell_set_auth_param(struct wpa_driver_marvell_data *drv,
					  int idx, u32 value)
{
	struct iwreq iwr;
	int ret = 0;

       wpa_printf(MSG_DEBUG, "%s, idx=%d, value=%d", __FUNCTION__, idx, value);

	memset(&iwr, 0, sizeof(iwr));
	strncpy(iwr.ifr_name, drv->ifname, IFNAMSIZ);
	iwr.u.param.flags = idx & IW_AUTH_INDEX;
	iwr.u.param.value = value;

	if (ioctl(drv->ioctl_sock, SIOCSIWAUTH, &iwr) < 0) {
		perror("ioctl[SIOCSIWAUTH]");
		fprintf(stderr, "marvell auth param %d value 0x%x - ",
			idx, value);
		ret = errno == EOPNOTSUPP ? -2 : -1;
	}

	return ret;
}


/**
 * wpa_driver_marvell_get_bssid - Get BSSID, SIOCGIWAP
 * @priv: Pointer to private marvell data from wpa_driver_marvell_init()
 * @bssid: Buffer for BSSID
 * Returns: 0 on success, -1 on failure
 */
int wpa_driver_marvell_get_bssid(void *priv, u8 *bssid)
{
	struct wpa_driver_marvell_data *drv = priv;
	struct iwreq iwr;
	int ret = 0;

	memset(&iwr, 0, sizeof(iwr));
	strncpy(iwr.ifr_name, drv->ifname, IFNAMSIZ);

	if (ioctl(drv->ioctl_sock, SIOCGIWAP, &iwr) < 0) {
		perror("ioctl[SIOCGIWAP]");
		ret = -1;
	}
	memcpy(bssid, iwr.u.ap_addr.sa_data, ETH_ALEN);

       wpa_printf(MSG_DEBUG, "%s, bssid="MACSTR, __FUNCTION__, MAC2STR(bssid));
       
	return ret;
}


/**
 * wpa_driver_marvell_set_bssid - Set BSSID, SIOCSIWAP
 * @priv: Pointer to private marvell data from wpa_driver_marvell_init()
 * @bssid: BSSID
 * Returns: 0 on success, -1 on failure
 */
int wpa_driver_marvell_set_bssid(void *priv, const u8 *bssid)
{
	struct wpa_driver_marvell_data *drv = priv;
	struct iwreq iwr;
	int ret = 0;

       if (bssid != NULL)
           wpa_printf(MSG_DEBUG, "%s, bssid="MACSTR, __FUNCTION__, MAC2STR(bssid));
        
	memset(&iwr, 0, sizeof(iwr));
	strncpy(iwr.ifr_name, drv->ifname, IFNAMSIZ);
	iwr.u.ap_addr.sa_family = ARPHRD_ETHER;
	if (bssid)
		memcpy(iwr.u.ap_addr.sa_data, bssid, ETH_ALEN);
	else
		memset(iwr.u.ap_addr.sa_data, 0, ETH_ALEN);

	if (ioctl(drv->ioctl_sock, SIOCSIWAP, &iwr) < 0) {
		perror("ioctl[SIOCSIWAP]");
		ret = -1;
	}

	return ret;
}


/**
 * wpa_driver_marvell_get_ssid - Get SSID, SIOCGIWESSID
 * @priv: Pointer to private marvell data from wpa_driver_marvell_init()
 * @ssid: Buffer for the SSID; must be at least 32 bytes long
 * Returns: SSID length on success, -1 on failure
 */
int wpa_driver_marvell_get_ssid(void *priv, u8 *ssid)
{
    struct wpa_driver_marvell_data *drv = priv;
    struct iwreq iwr;
    int ret = 0;

    wpa_printf(MSG_DEBUG, "%s is called.", __FUNCTION__);

    memset(&iwr, 0, sizeof(iwr));
    strncpy(iwr.ifr_name, drv->ifname, IFNAMSIZ);
    iwr.u.essid.pointer = (caddr_t) ssid;
    iwr.u.essid.length = 32;

    if (ioctl(drv->ioctl_sock, SIOCGIWESSID, &iwr) < 0) {
    	perror("ioctl[SIOCGIWESSID]");
    	ret = -1;
    } else {
    	ret = iwr.u.essid.length;
    	if (ret > 32)
    		ret = 32;
    	/* Some drivers include nul termination in the SSID, so let's
    	 * remove it here before further processing. WE-21 changes this
    	 * to explicitly require the length _not_ to include nul
    	 * termination. */
    	if (ret > 0 && ssid[ret - 1] == '\0' &&
    	    drv->we_version_compiled < 21)
    		ret--;
    }

    ssid[ret]=0;
    wpa_printf(MSG_DEBUG, "%s: ssid=%s (ret=%d)", __FUNCTION__, ssid, ret);
    
    return ret;
}


/**
 * wpa_driver_marvell_set_ssid - Set SSID, SIOCSIWESSID
 * @priv: Pointer to private marvell data from wpa_driver_marvell_init()
 * @ssid: SSID
 * @ssid_len: Length of SSID (0..32)
 * Returns: 0 on success, -1 on failure
 */
int wpa_driver_marvell_set_ssid(void *priv, const u8 *ssid, size_t ssid_len)
{
    struct wpa_driver_marvell_data *drv = priv;
    struct iwreq iwr;
    int ret = 0;
    char buf[33];

    wpa_printf(MSG_DEBUG, "%s, ssid=%s (len=%d)", __FUNCTION__, ssid, ssid_len);
        
    if (ssid_len > 32)
    	return -1;

    memset(&iwr, 0, sizeof(iwr));
    strncpy(iwr.ifr_name, drv->ifname, IFNAMSIZ);
    /* flags: 1 = ESSID is active, 0 = not (promiscuous) */
    iwr.u.essid.flags = (ssid_len != 0);
    memset(buf, 0, sizeof(buf));
    memcpy(buf, ssid, ssid_len);
    iwr.u.essid.pointer = (caddr_t) buf;
#if 0 /* Don't do it for Marvell driver */
    if (drv->we_version_compiled < 21) {
    	/* For historic reasons, set SSID length to include one extra
    	 * character, C string nul termination, even though SSID is
    	 * really an octet string that should not be presented as a C
    	 * string. Some Linux drivers decrement the length by one and
    	 * can thus end up missing the last octet of the SSID if the
    	 * length is not incremented here. WE-21 changes this to
    	 * explicitly require the length _not_ to include nul
    	 * termination. */
    	if (ssid_len)
    		ssid_len++;
    }
#endif
    iwr.u.essid.length = ssid_len;

    if (ioctl(drv->ioctl_sock, SIOCSIWESSID, &iwr) < 0) {
    	perror("ioctl[SIOCSIWESSID]");
    	ret = -1;
    }
    return ret;
}


/**
 * wpa_driver_marvell_set_freq - Set frequency/channel, SIOCSIWFREQ
 * @priv: Pointer to private marvell data from wpa_driver_marvell_init()
 * @freq: Frequency in MHz
 * Returns: 0 on success, -1 on failure
 */
int wpa_driver_marvell_set_freq(void *priv, int freq)
{
    struct wpa_driver_marvell_data *drv = priv;
    struct iwreq iwr;
    int ret = 0;

    wpa_printf(MSG_DEBUG, "%s, freq=%d", __FUNCTION__, freq);

    if (wpa_driver_marvell_domain_validate_channel(freq) == 0)
    {
        wpa_printf(MSG_DEBUG, "Invalid channel=%d!", freq);
        return -1;
    }
    
    memset(&iwr, 0, sizeof(iwr));
    strncpy(iwr.ifr_name, drv->ifname, IFNAMSIZ);
    iwr.u.freq.m = freq * 100000;
    iwr.u.freq.e = 1;

    if (ioctl(drv->ioctl_sock, SIOCSIWFREQ, &iwr) < 0) {
        perror("ioctl[SIOCSIWFREQ]");
        ret = -1;
    }

    return ret;
}

#ifdef AUTOLINK
int wpa_driver_marvell_autolink_updateconfiguration(struct wpa_driver_marvell_data *drv, 
    struct wpa_supplicant *wpa_s)
{
    unsigned char ssid[33], rsnmode[128], buf[128];
    int value;

    wpa_printf(MSG_DEBUG, "%s: updating config file - %s.", __FUNCTION__, wpa_s->confname);

    /* save essid */
    if (wpa_driver_marvell_get_ssid(drv, ssid) < 0)
    {
        wpa_printf(MSG_DEBUG, "Get ssid failed.");
        return -1;
    }

    memset(wpa_s->conf->ssid->ssid, 0, strlen(ssid));
    wpa_s->conf->ssid->ssid_len = strlen(ssid);
    strcpy(wpa_s->conf->ssid->ssid, ssid);

    wpa_printf(MSG_DEBUG, "Updating SSID=%s (len=%d)", wpa_s->conf->ssid->ssid, wpa_s->conf->ssid->ssid_len);

    /* save autolink config */
#if 0    
    if (iwpriv_ioctl(drv, WC_IOCTL_SETNONE_GETONEINT, WC_PARAM_AUTOLINK_GET_ENABLE, &value, sizeof(int)) < 0)
    {
        wpa_printf(MSG_DEBUG, "Get autolink enable failed.");
        return -1;
    }
    wpa_s->conf->ssid->al_enable = value;
#else

    /* must set al_enable to 0 while autolink got succeeded */
    wpa_s->conf->ssid->al_enable = 0;

#endif

    wpa_printf(MSG_DEBUG, "Updating al_enable=%d", wpa_s->conf->ssid->al_enable);

    if (iwpriv_ioctl(drv, WC_IOCTL_SETNONE_GETONEINT, WC_PARAM_AUTOLINK_GET_SECURITY_MODE, &value, sizeof(int)) < 0)
    {
        wpa_printf(MSG_DEBUG, "Get autolink security mode failed.");
        return -1;
    }
    wpa_s->conf->ssid->al_sec = value;

    wpa_printf(MSG_DEBUG, "Updating al_sec=%d", wpa_s->conf->ssid->al_sec);
    
    if (iwpriv_ioctl(drv, WC_IOCTL_SETNONE_GETONEINT, WC_PARAM_AUTOLINK_GET_TIME, &value, sizeof(int)) < 0)
    {
        wpa_printf(MSG_DEBUG, "Get  autolink on time failed.");
        return -1;
    }
    wpa_s->conf->ssid->al_ontime = value;

    wpa_printf(MSG_DEBUG, "Updating al_ontime=%d", wpa_s->conf->ssid->al_ontime);
    
    /* save RSN security config */
    memset(rsnmode, 0x00, sizeof(rsnmode));
    if (iwpriv_ioctl(drv, WC_IOCTL_SETNONE_GET128CHAR, WC_PARAM_GET_RSNMODE, rsnmode, 128) < 0)
    {
        wpa_printf(MSG_DEBUG, "Get rsn mode failed.");
        return -1;
    }

    if (strncmp(rsnmode, "wpa2", 4)==0)
        wpa_s->conf->ssid->proto = WPA_PROTO_RSN;    
    else if (strncmp(rsnmode, "wpa", 3)==0)
        wpa_s->conf->ssid->proto = WPA_PROTO_WPA;

    wpa_printf(MSG_DEBUG, "Updating proto=%d (WPA=%d, RSN=%d)", 
        wpa_s->conf->ssid->proto, WPA_PROTO_WPA, WPA_PROTO_RSN);
    
    memset(buf, 0x00, sizeof(buf));
    if (iwpriv_ioctl(drv, WC_IOCTL_SETNONE_GET128CHAR, WC_PARAM_GET_PASSPHRASE, buf, 128) < 0)
    {
        wpa_printf(MSG_DEBUG, "Get passphrase failed.");
        return -1;
    }
    strcpy(wpa_s->conf->ssid->passphrase, buf);

    {
        int len=0;
        len = strlen(wpa_s->conf->ssid->passphrase);
        wpa_printf(MSG_DEBUG, "[%d]=0x%x", len-1, wpa_s->conf->ssid->passphrase[len-1]);
        if (wpa_s->conf->ssid->passphrase[len-1] == '\n')  /* strip newline (0xa) if exists */
            wpa_s->conf->ssid->passphrase[len-1] = 0;
    }

    wpa_printf(MSG_DEBUG, "Updating passphrase=%s (len=%d)", 
        wpa_s->conf->ssid->passphrase, strlen(wpa_s->conf->ssid->passphrase));
    
    if (strstr(rsnmode, "psk"))
        wpa_s->conf->ssid->key_mgmt = WPA_KEY_MGMT_PSK;
    else
        wpa_s->conf->ssid->key_mgmt = WPA_KEY_MGMT_IEEE8021X;

    wpa_printf(MSG_DEBUG, "Updating key_mgmt=%d (PSK=%d, IEEE8021X=%d), psk_set=%d", 
        wpa_s->conf->ssid->key_mgmt, WPA_KEY_MGMT_PSK, WPA_KEY_MGMT_IEEE8021X, 
        wpa_s->conf->ssid->psk_set);

    wpa_printf(MSG_DEBUG, "wpa_s->conf->ssid=0x%x", wpa_s->conf->ssid);
    wpa_config_update_psk(wpa_s->conf->ssid);

    if (strstr(rsnmode, "tkip"))
    {
        wpa_s->conf->ssid->pairwise_cipher = WPA_CIPHER_TKIP;
        wpa_s->conf->ssid->group_cipher = WPA_CIPHER_TKIP;
    }
    else
    {
        wpa_s->conf->ssid->pairwise_cipher = WPA_CIPHER_CCMP;
        wpa_s->conf->ssid->group_cipher = WPA_CIPHER_CCMP;
    }

    wpa_printf(MSG_DEBUG, "Updating pairwise_cipher=%d, group_cipher=%d (TKIP=%d, CCMP=%d)",
        wpa_s->conf->ssid->pairwise_cipher, wpa_s->conf->ssid->group_cipher,
        WPA_CIPHER_TKIP, WPA_CIPHER_CCMP);
    
    if (wpa_config_write(wpa_s->confname, wpa_s->conf) < 0)
    {
        wpa_printf(MSG_DEBUG, "%s: writing config error!", __FUNCTION__);
        return -1;
    }
    
    wpa_printf(MSG_DEBUG, "%s: updating config file successfully.", __FUNCTION__);

    /* re-initialize WPA security */
    wpa_driver_marvell_set_auth_param(drv, IW_AUTH_WPA_ENABLED, 1);

    return 0;
}
#endif /* AUTOLINK */
            
static void
wpa_driver_marvell_event_wireless_custom(struct wpa_driver_marvell_data *drv,
				      void *ctx, char *custom)
{
    struct wpa_supplicant *wpa_s = (struct wpa_supplicant *)drv->ctx;
    union wpa_event_data data;

    wpa_printf(MSG_DEBUG, "Custom wireless event: '%s'", custom);

    if (wpa_s->conf->ssid->mode == 1) 
        return; /* Ad-Hoc mode, do nothing here */
    
    memset(&data, 0, sizeof(data));
    /* Host AP driver */
    if ((strncmp(custom+18, "MLME_ROAM_REQUEST", 17) == 0) && 
        (wpa_s->wpa_state == WPA_COMPLETED) ) {
        /* Roaming request is allowed only in WPA_COMPLETED state */
        syslog(LOG_INFO, " ===> %s <===\n", custom+18);
        wpa_s->disconnected = 0;
        wpa_s->reassociate = 1;
        wpa_s->conf->ssid->bssid_set = 0;
        wpa_s->roaming = 1;
        /* Add current AP to blacklist and look for next roam candidate in the scan table */
        wpa_blacklist_add(wpa_s, wpa_s->bssid);        
        wpa_supplicant_event(ctx, EVENT_SCAN_RESULTS, NULL);
    }
    else if (strncmp(custom, "MLME-MICHAELMICFAILURE.indication", 33) == 0) {
            data.michael_mic_failure.unicast =	strstr(custom, " unicast ") != NULL;
            /* TODO: parse parameters(?) */
            wpa_supplicant_event(ctx, EVENT_MICHAEL_MIC_FAILURE, &data);
    } 
    else if (strncmp(custom, "ASSOCINFO(ReqIEs=", 17) == 0) {
        char *spos;
        int bytes;

        spos = custom + 17;

        bytes = strspn(spos, "0123456789abcdefABCDEF");
        if (!bytes || (bytes & 1))
            return;
        bytes /= 2;

        data.assoc_info.req_ies = malloc(bytes);
        if (data.assoc_info.req_ies == NULL)
            return;

        data.assoc_info.req_ies_len = bytes;
        hexstr2bin(spos, data.assoc_info.req_ies, bytes);

        spos += bytes * 2;

        data.assoc_info.resp_ies = NULL;
        data.assoc_info.resp_ies_len = 0;

        if (strncmp(spos, " RespIEs=", 9) == 0) {
            spos += 9;

            bytes = strspn(spos, "0123456789abcdefABCDEF");
            if (!bytes || (bytes & 1))
                goto done;
            bytes /= 2;

            data.assoc_info.resp_ies = malloc(bytes);
            if (data.assoc_info.resp_ies == NULL)
                goto done;

            data.assoc_info.resp_ies_len = bytes;
            hexstr2bin(spos, data.assoc_info.resp_ies, bytes);
        }

        wpa_supplicant_event(ctx, EVENT_ASSOCINFO, &data);

done:
        free(data.assoc_info.resp_ies);
        free(data.assoc_info.req_ies);
    }
#ifdef AUTOLINK
    else if (strncmp(custom+18, WLSYSLOG_MSG_AUTOLINK_DONE, sizeof(WLSYSLOG_MSG_AUTOLINK_DONE)) == 0) {
        /* handle AUTOLINK event */
        syslog(LOG_INFO, " ===> AUTOLINK DONE <===\n");
        wpa_driver_marvell_autolink_updateconfiguration(drv, ctx);
    } else if (strncmp(custom+18, WLSYSLOG_MSG_AUTOLINK_SUCCESS, sizeof(WLSYSLOG_MSG_AUTOLINK_SUCCESS)) == 0) {
        syslog(LOG_INFO, " ===> AUTOLINK SUCCESS <===\n");
    } else if (strncmp(custom+18, WLSYSLOG_MSG_AUTOLINK_FAIL, sizeof(WLSYSLOG_MSG_AUTOLINK_FAIL)) == 0) {
        u8 default_ssid[33]={0};
        int i;
        
        syslog(LOG_INFO, " ===> AUTOLINK FAIL <===\n");
        wpa_supplicant_cancel_scan(wpa_s);
        wpa_s->conf->ssid->al_enable = 0; /* set autolink disabled, allow to associate with any AP */

        /* restore back to non-security mode */
        wpa_driver_marvell_get_ssid(drv, default_ssid);
        wpa_s->conf->ssid->ssid_len = strlen(default_ssid);
        memset(wpa_s->conf->ssid->ssid, 0, MAX_SSID_LEN);
        strcpy(wpa_s->conf->ssid->ssid, default_ssid);

        wpa_s->conf->ssid->bssid_set = 0;
        wpa_s->conf->ssid->key_mgmt = WPA_KEY_MGMT_NONE;
        wpa_s->conf->ssid->pairwise_cipher = WPA_CIPHER_NONE;
        wpa_s->conf->ssid->group_cipher = WPA_CIPHER_NONE;
        for (i = 0; i < NUM_WEP_KEYS; i++) 
		wpa_s->conf->ssid->wep_key_len[i] = 0;
    
        wpa_supplicant_set_non_wpa_policy(wpa_s, wpa_s->conf->ssid);
        wpa_supplicant_req_scan(wpa_s, 5, 0);
    }
#endif /* AUTOLINK */
    else if (strncmp(custom+18, WLSYSLOG_MSG_WPS_PBC_REQUEST, sizeof(WLSYSLOG_MSG_WPS_PBC_REQUEST)) == 0) {
        syslog(LOG_INFO, " ===> WPS PBC REQUEST <===\n");
        wpa_printf(MSG_DEBUG, "WPS Push Botton triggered.");
        drv->pbc_mode=1;
        if (drv->pbc_tail == NULL)
        {
            drv->pbc_head = malloc(sizeof(struct pbc_button));
            if (drv->pbc_head != NULL)
            {
                drv->pbc_head->next = NULL;
                drv->pbc_tail = drv->pbc_head;
             }
        }
        else
        {
            struct pbc_button *tmp;
            tmp = malloc(sizeof(struct pbc_button));
            if (tmp != NULL)
            {
                tmp->next = NULL;
                drv->pbc_tail->next = tmp;
                drv->pbc_tail = tmp;
            }
        }
        eloop_register_timeout(120, 0, wpa_driver_marvell_wps_pbc_timeout, wpa_s, NULL); /* 120-second walk time */
    }
    else if (strncmp(custom+18, WLSYSLOG_MSG_KEYPAD_PRESSED, sizeof(WLSYSLOG_MSG_KEYPAD_PRESSED)) == 0) {
        syslog(LOG_INFO, " ===> KEYPAD PRESSED <===\n");
        if (wpa_s->wpa_state != WPA_COMPLETED)
        {
            radio_sleep_time = wpa_s->conf->min_sleep;  /* reset to min sleep time */
            eloop_cancel_timeout(wpa_driver_marvell_power_wakeup, wpa_s, NULL);
            eloop_register_timeout(1, 0, wpa_driver_marvell_power_wakeup, wpa_s, NULL);
        }
    }
}

static int wpa_driver_marvell_event_wireless_michaelmicfailure(
	struct wpa_driver_marvell_data *drv, void *ctx, const char *ev, int len)
{
	const struct iw_michaelmicfailure *mic;
	union wpa_event_data data;

	if (len < sizeof(*mic))
		return -1;

	mic = (const struct iw_michaelmicfailure *) ev;

	wpa_printf(MSG_DEBUG, "Michael MIC failure wireless event: "
		   "flags=0x%x src_addr=" MACSTR, mic->flags,
		   MAC2STR(mic->src_addr.sa_data));

	memset(&data, 0, sizeof(data));
	data.michael_mic_failure.unicast = !(mic->flags & IW_MICFAILURE_GROUP);
	wpa_supplicant_event(ctx, EVENT_MICHAEL_MIC_FAILURE, &data);

	return 0;
}


static int wpa_driver_marvell_event_wireless_pmkidcand(
	struct wpa_driver_marvell_data *drv, void *ctx, const char *ev, int len)
{
	const struct iw_pmkid_cand *cand;
	union wpa_event_data data;
	const u8 *addr;

	if (len < sizeof(*cand))
		return -1;

	cand = (const struct iw_pmkid_cand *) ev;
	addr = (const u8 *) cand->bssid.sa_data;

	wpa_printf(MSG_DEBUG, "PMKID candidate wireless event: "
		   "flags=0x%x index=%d bssid=" MACSTR, cand->flags,
		   cand->index, MAC2STR(addr));

	memset(&data, 0, sizeof(data));
	memcpy(data.pmkid_candidate.bssid, addr, ETH_ALEN);
	data.pmkid_candidate.index = cand->index;
	data.pmkid_candidate.preauth = cand->flags & IW_PMKID_CAND_PREAUTH;
	wpa_supplicant_event(drv->ctx, EVENT_PMKID_CANDIDATE, &data);

	return 0;
}


static int wpa_driver_marvell_event_wireless_assocreqie(
	struct wpa_driver_marvell_data *drv, void *ctx, const char *ev, int len)
{
	if (len < 0)
		return -1;

	wpa_hexdump(MSG_DEBUG, "AssocReq IE wireless event", (const u8 *) ev,  len);
	free(drv->assoc_req_ies);
	drv->assoc_req_ies = malloc(len);
	if (drv->assoc_req_ies == NULL) {
		drv->assoc_req_ies_len = 0;
		return -1;
	}
	memcpy(drv->assoc_req_ies, ev, len);
	drv->assoc_req_ies_len = len;

	return 0;
}


static int wpa_driver_marvell_event_wireless_assocrespie(
	struct wpa_driver_marvell_data *drv, void *ctx, const char *ev, int len)
{
	if (len < 0)
		return -1;

	wpa_hexdump(MSG_DEBUG, "AssocResp IE wireless event", (const u8 *) ev,
		    len);
	free(drv->assoc_resp_ies);
	drv->assoc_resp_ies = malloc(len);
	if (drv->assoc_resp_ies == NULL) {
		drv->assoc_resp_ies_len = 0;
		return -1;
	}
	memcpy(drv->assoc_resp_ies, ev, len);
	drv->assoc_resp_ies_len = len;

	return 0;
}


static void wpa_driver_marvell_event_assoc_ies(struct wpa_driver_marvell_data *drv)
{
	union wpa_event_data data;

	if (drv->assoc_req_ies == NULL && drv->assoc_resp_ies == NULL)
		return;

	memset(&data, 0, sizeof(data));
	if (drv->assoc_req_ies) {
		data.assoc_info.req_ies = drv->assoc_req_ies;
		drv->assoc_req_ies = NULL;
		data.assoc_info.req_ies_len = drv->assoc_req_ies_len;
	}
	if (drv->assoc_resp_ies) {
		data.assoc_info.resp_ies = drv->assoc_resp_ies;
		drv->assoc_resp_ies = NULL;
		data.assoc_info.resp_ies_len = drv->assoc_resp_ies_len;
	}

	wpa_supplicant_event(drv->ctx, EVENT_ASSOCINFO, &data);

	free(data.assoc_info.req_ies);
	free(data.assoc_info.resp_ies);
}


static void wpa_driver_marvell_event_wireless(struct wpa_driver_marvell_data *drv,
					   void *ctx, char *data, int len)
{
    struct wpa_supplicant *wpa_s = (struct wpa_supplicant *)drv->ctx;
    struct iw_event iwe_buf, *iwe = &iwe_buf;
    char *pos, *end, *custom, *buf;

    pos = data;
    end = data + len;

    while (pos + IW_EV_LCP_LEN <= end) {
        /* Event data may be unaligned, so make a local, aligned copy
         * before processing. */
        memcpy(&iwe_buf, pos, IW_EV_LCP_LEN);
        wpa_printf(MSG_DEBUG, "Wireless event: cmd=0x%x len=%d", iwe->cmd, iwe->len);
        if (iwe->len <= IW_EV_LCP_LEN)
            return;

        custom = pos + IW_EV_POINT_LEN;
        if (drv->we_version_compiled > 18 &&
            (iwe->cmd == IWEVMICHAELMICFAILURE ||
             iwe->cmd == IWEVCUSTOM ||
             iwe->cmd == IWEVASSOCREQIE ||
             iwe->cmd == IWEVASSOCRESPIE ||
             iwe->cmd == IWEVPMKIDCAND)) {
            /* WE-19 removed the pointer from struct iw_point */
                char *dpos = (char *) &iwe_buf.u.data.length;
                int dlen = dpos - (char *) &iwe_buf;
                memcpy(dpos, pos + IW_EV_LCP_LEN, sizeof(struct iw_event) - dlen);
        } else {
                memcpy(&iwe_buf, pos, sizeof(struct iw_event));
                custom += IW_EV_POINT_OFF;
        }

        switch (iwe->cmd) {
            case SIOCGIWAP:
                wpa_printf(MSG_DEBUG, "Wireless event: new AP: "MACSTR,
				   MAC2STR((u8 *) iwe->u.ap_addr.sa_data));
                if (memcmp(iwe->u.ap_addr.sa_data, "\x00\x00\x00\x00\x00\x00", ETH_ALEN) == 0
                     ||memcmp(iwe->u.ap_addr.sa_data, "\x44\x44\x44\x44\x44\x44", ETH_ALEN) == 0)
                {
                    syslog(LOG_INFO, " ===> LINK LOSS <===\n");
                    if (drv->assoc_req_ies != NULL)
                    {
                        free(drv->assoc_req_ies);
                        drv->assoc_req_ies = NULL;
                    }
                    if (drv->assoc_resp_ies != NULL)
                    {
                        free(drv->assoc_resp_ies);
                        drv->assoc_resp_ies = NULL;
                    }

                    /* Optimize the speed -*/
                    /* get random number for key nonce here rather than in the middle of 4-way hsk */
                    if (hostapd_get_rand(wpa_s->wpa->snonce, WPA_NONCE_LEN)) {
                        wpa_printf(MSG_DEBUG, "WPA: Failed to get random data for SNonce");
                        break;
                    }
                    wpa_s->roaming = 0;
                    wpa_supplicant_cancel_auth_timeout(wpa_s);
                    wpa_blacklist_clear(wpa_s);
                    wpa_supplicant_event(ctx, EVENT_DISASSOC, NULL);

                    /*if (is_wps_configured(wpa_s->conf->ssid))
                    {
                        wpa_supplicant_req_scan(wpa_s, 1, 0);
                        break;
                    }*/

                    if (consecutive_scan_times >= wpa_s->conf->scan_times-1)
                    {
                        consecutive_scan_times = 0;
                        
                        /* start a sleep timer */
                        wpa_driver_marvell_set_sleep_timer(drv, radio_sleep_time);
                        radio_sleep_time += wpa_s->conf->time_step;
                        if (radio_sleep_time > wpa_s->conf->max_sleep)
                            radio_sleep_time = wpa_s->conf->max_sleep;
                            
                        /* power down radio */
                        syslog(LOG_INFO, "Powering down radio...sleep time=%d sec\n", radio_sleep_time);
                        wpa_printf(MSG_DEBUG, "Powering down radio...sleep time=%d sec\n", radio_sleep_time);
                        wpa_driver_marvell_set_radio_off(drv);
                    }
                    else
                    {
                        consecutive_scan_times ++;
                        wpa_supplicant_req_scan(wpa_s, 1, 0);
                    }
                    
                } else {
                    syslog(LOG_INFO, " ===> ASSOCIATED <===\n");
                    consecutive_scan_times = 0;
                    radio_sleep_time = wpa_s->conf->min_sleep;  /* reset to min sleep time */
                    wpa_driver_marvell_event_assoc_ies(drv);
                    wpa_supplicant_event(ctx, EVENT_ASSOC, NULL);
                }
                break;
                
            case IWEVMICHAELMICFAILURE:
            {
                struct iw_michaelmicfailure *mic;
                mic = (struct iw_michaelmicfailure *)custom;
                syslog(LOG_INFO, " ===> Michael MIC failure detected (%s) <===", 
                        (mic->flags & IW_MICFAILURE_GROUP) ? "multicast" : "unicast");
                wpa_driver_marvell_event_wireless_michaelmicfailure(drv, ctx, custom, iwe->u.data.length);
            }
            break;

            case IWEVCUSTOM:
                if (custom + iwe->u.data.length > end)
                    return;
                buf = malloc(iwe->u.data.length + 1);
                if (buf == NULL)
                    return;
                memcpy(buf, custom, iwe->u.data.length);
                buf[iwe->u.data.length] = '\0';
                wpa_driver_marvell_event_wireless_custom(drv, ctx, buf);
                free(buf);
                break;
                
            case SIOCGIWSCAN:
                syslog(LOG_INFO, " ===> SCAN DONE <===\n");
                eloop_cancel_timeout(wpa_driver_marvell_scan_timeout, drv, ctx);
                wpa_supplicant_event(ctx, EVENT_SCAN_RESULTS, NULL);
                break;
                
            case IWEVASSOCREQIE:
                wpa_driver_marvell_event_wireless_assocreqie(drv, ctx, custom, iwe->u.data.length);
                break;
                
            case IWEVASSOCRESPIE:
                wpa_driver_marvell_event_wireless_assocrespie(drv, ctx, custom, iwe->u.data.length);
                break;
                
            case IWEVPMKIDCAND:
                wpa_driver_marvell_event_wireless_pmkidcand(drv, ctx, custom, iwe->u.data.length);
                break;
        }

        pos += iwe->len;
    }
}


static void wpa_driver_marvell_event_link(struct wpa_driver_marvell_data *drv,
				       void *ctx, char *buf, size_t len,
				       int del)
{
	union wpa_event_data event;

	memset(&event, 0, sizeof(event));
	if (len > sizeof(event.interface_status.ifname))
		len = sizeof(event.interface_status.ifname) - 1;
	memcpy(event.interface_status.ifname, buf, len);
	event.interface_status.ievent = del ? EVENT_INTERFACE_REMOVED :
		EVENT_INTERFACE_ADDED;

	wpa_printf(MSG_DEBUG, "RTM_%sLINK, IFLA_IFNAME: Interface '%s' %s",
		   del ? "DEL" : "NEW",
		   event.interface_status.ifname,
		   del ? "removed" : "added");

	wpa_supplicant_event(ctx, EVENT_INTERFACE_STATUS, &event);
}


static void wpa_driver_marvell_event_rtm_newlink(struct wpa_driver_marvell_data *drv,
					      void *ctx, struct nlmsghdr *h,
					      int len)
{
	struct ifinfomsg *ifi;
	int attrlen, nlmsg_len, rta_len;
	struct rtattr * attr;

	if (len < sizeof(*ifi))
		return;

	ifi = NLMSG_DATA(h);

	if (drv->ifindex != ifi->ifi_index && drv->ifindex2 != ifi->ifi_index)
	{
		wpa_printf(MSG_DEBUG, "Ignore event for foreign ifindex %d",
			   ifi->ifi_index);
		return;
	}

	nlmsg_len = NLMSG_ALIGN(sizeof(struct ifinfomsg));

	attrlen = h->nlmsg_len - nlmsg_len;
	if (attrlen < 0)
		return;

	attr = (struct rtattr *) (((char *) ifi) + nlmsg_len);

	rta_len = RTA_ALIGN(sizeof(struct rtattr));
	while (RTA_OK(attr, attrlen)) {
		if (attr->rta_type == IFLA_WIRELESS) {
			wpa_driver_marvell_event_wireless(
				drv, ctx, ((char *) attr) + rta_len,
				attr->rta_len - rta_len);
		} else if (attr->rta_type == IFLA_IFNAME) {
			wpa_driver_marvell_event_link(drv, ctx,
						   ((char *) attr) + rta_len,
						   attr->rta_len - rta_len, 0);
		}
		attr = RTA_NEXT(attr, attrlen);
	}
}


static void wpa_driver_marvell_event_rtm_dellink(struct wpa_driver_marvell_data *drv,
					      void *ctx, struct nlmsghdr *h,
					      int len)
{
	struct ifinfomsg *ifi;
	int attrlen, nlmsg_len, rta_len;
	struct rtattr * attr;

	if (len < sizeof(*ifi))
		return;

	ifi = NLMSG_DATA(h);

	nlmsg_len = NLMSG_ALIGN(sizeof(struct ifinfomsg));

	attrlen = h->nlmsg_len - nlmsg_len;
	if (attrlen < 0)
		return;

	attr = (struct rtattr *) (((char *) ifi) + nlmsg_len);

	rta_len = RTA_ALIGN(sizeof(struct rtattr));
	while (RTA_OK(attr, attrlen)) {
		if (attr->rta_type == IFLA_IFNAME) {
			wpa_driver_marvell_event_link(drv, ctx,
						   ((char *) attr) + rta_len,
						   attr->rta_len - rta_len, 1);
		}
		attr = RTA_NEXT(attr, attrlen);
	}
}


static void wpa_driver_marvell_event_receive(int sock, void *eloop_ctx,
					  void *sock_ctx)
{
	char buf[8192];
	int left;
	struct sockaddr_nl from;
	socklen_t fromlen;
	struct nlmsghdr *h;

	fromlen = sizeof(from);
	left = recvfrom(sock, buf, sizeof(buf), MSG_DONTWAIT,
			(struct sockaddr *) &from, &fromlen);
	if (left < 0) {
		if (errno != EINTR && errno != EAGAIN)
			perror("recvfrom(netlink)");
		return;
	}

	h = (struct nlmsghdr *) buf;
	while (left >= sizeof(*h)) {
		int len, plen;

		len = h->nlmsg_len;
		plen = len - sizeof(*h);
		if (len > left || plen < 0) {
			wpa_printf(MSG_DEBUG, "Malformed netlink message: "
				   "len=%d left=%d plen=%d",
				   len, left, plen);
			break;
		}

		switch (h->nlmsg_type) {
		case RTM_NEWLINK:
			wpa_driver_marvell_event_rtm_newlink(eloop_ctx, sock_ctx,
							  h, plen);
			break;
		case RTM_DELLINK:
			wpa_driver_marvell_event_rtm_dellink(eloop_ctx, sock_ctx,
							  h, plen);
			break;
		}

		len = NLMSG_ALIGN(len);
		left -= len;
		h = (struct nlmsghdr *) ((char *) h + len);
	}

	if (left > 0) {
		wpa_printf(MSG_DEBUG, "%d extra bytes in the end of netlink "
			   "message", left);
	}
}


/**
 * wpa_driver_marvell_get_ifflags - Get interface flags (SIOCGIFFLAGS)
 * @drv: driver_marvell private data
 * @flags: Pointer to returned flags value
 * Returns: 0 on success, -1 on failure
 */
int wpa_driver_marvell_get_ifflags(struct wpa_driver_marvell_data *drv, int *flags)
{
	struct ifreq ifr;

	memset(&ifr, 0, sizeof(ifr));
	strncpy(ifr.ifr_name, drv->ifname, IFNAMSIZ);
	if (ioctl(drv->ioctl_sock, SIOCGIFFLAGS, (caddr_t) &ifr) < 0) {
		perror("ioctl[SIOCGIFFLAGS]");
		return -1;
	}
	*flags = ifr.ifr_flags & 0xffff;
	return 0;
}


/**
 * wpa_driver_marvell_set_ifflags - Set interface flags (SIOCSIFFLAGS)
 * @drv: driver_marvell private data
 * @flags: New value for flags
 * Returns: 0 on success, -1 on failure
 */
int wpa_driver_marvell_set_ifflags(struct wpa_driver_marvell_data *drv, int flags)
{
	struct ifreq ifr;

	memset(&ifr, 0, sizeof(ifr));
	strncpy(ifr.ifr_name, drv->ifname, IFNAMSIZ);
	ifr.ifr_flags = flags & 0xffff;
	if (ioctl(drv->ioctl_sock, SIOCSIFFLAGS, (caddr_t) &ifr) < 0) {
		perror("SIOCSIFFLAGS");
		return -1;
	}
	return 0;
}


/**
 * wpa_driver_marvell_init - Initialize WE driver interface
 * @ctx: context to be used when calling wpa_supplicant functions,
 * e.g., wpa_supplicant_event()
 * @ifname: interface name, e.g., wlan0
 * Returns: Pointer to private data, %NULL on failure
 */
void * wpa_driver_marvell_init(void *ctx, const char *ifname)
{
    int s, flags;
    struct sockaddr_nl local;
    struct wpa_driver_marvell_data *drv;
    struct wpa_supplicant *wpa_s = ctx;
    int enableWPASup;

    drv = malloc(sizeof(*drv));
    if (drv == NULL)
        return NULL;
    memset(drv, 0, sizeof(*drv));
    drv->ctx = ctx;
    strncpy(drv->ifname, ifname, sizeof(drv->ifname));

    drv->ioctl_sock = socket(PF_INET, SOCK_DGRAM, 0);
    if (drv->ioctl_sock < 0) {
        perror("socket(PF_INET,SOCK_DGRAM)");
        free(drv);
        return NULL;
    }

    s = socket(PF_NETLINK, SOCK_RAW, NETLINK_ROUTE);
    if (s < 0) {
        perror("socket(PF_NETLINK,SOCK_RAW,NETLINK_ROUTE)");
        close(drv->ioctl_sock);
        free(drv);
        return NULL;
    }

    memset(&local, 0, sizeof(local));
    local.nl_family = AF_NETLINK;
    local.nl_groups = RTMGRP_LINK;
    if (bind(s, (struct sockaddr *) &local, sizeof(local)) < 0) {
        perror("bind(netlink)");
        close(s);
        close(drv->ioctl_sock);
        free(drv);
        return NULL;
    }

    eloop_register_read_sock(s, wpa_driver_marvell_event_receive, drv, ctx);
    drv->event_sock = s;

    /*
     * Make sure that the driver does not have any obsolete PMKID entries.
     */
    wpa_driver_marvell_flush_pmkid(drv);

    if (wpa_s->conf->ssid->mode == 0) /* Infrastructure mode */
    {
        if (wpa_driver_marvell_set_mode(drv, 0) < 0) {
            printf("Could not configure driver to use managed mode\n");
            return NULL;
        }
    }
    else if (wpa_s->conf->ssid->mode == 1) /* Ad-Hoc mode */
    {
        /* set mode */
        if (wpa_driver_marvell_set_mode(drv, 1) < 0) {
            printf("Could not configure driver to use Ad-Hoc mode\n");
            return NULL;
        }
        /* set essid */
        if (wpa_driver_marvell_set_ssid(drv, wpa_s->conf->ssid->ssid, wpa_s->conf->ssid->ssid_len) < 0)
            return NULL;

        if (wpa_s->conf->ssid->wep_key_len[wpa_s->conf->ssid->wep_tx_keyidx] != 0)
        {
            if (wpa_driver_marvell_set_auth_param(drv, IW_AUTH_PRIVACY_INVOKED, 1) < 0)
                return NULL;
        }
        else
        {
            if (wpa_driver_marvell_set_auth_param(drv, IW_AUTH_PRIVACY_INVOKED, 0) < 0)
                return NULL;
        }
    }

    if (wpa_driver_marvell_get_ifflags(drv, &flags) != 0 ||
        wpa_driver_marvell_set_ifflags(drv, flags | IFF_UP) != 0) {
        printf("Could not set interface '%s' UP\n", drv->ifname);
    }

    wpa_driver_marvell_get_range(drv);

    drv->ifindex = if_nametoindex(drv->ifname);

    if (strncmp(ifname, "wlan", 4) == 0) {
        /*
         * Host AP driver may use both wlan# and wifi# interface in
         * wireless events. Since some of the versions included WE-18
         * support, let's add the alternative ifindex also from
         * driver_marvell.c for the time being. This may be removed at
         * some point once it is believed that old versions of the
         * driver are not in use anymore.
         */
        char ifname2[IFNAMSIZ + 1];
        strncpy(ifname2, ifname, sizeof(ifname2));
        memcpy(ifname2, "wifi", 4);
        wpa_driver_marvell_alternative_ifindex(drv, ifname2);
    }

#ifdef AUTOLINK
    /* If AUTOLINK is set, config marvell driver and start AUTOLINK at this moment */
    wpa_printf(MSG_DEBUG, "%s: config AUTOLINK. (enable=%d)", __FUNCTION__, wpa_s->conf->ssid->al_enable);
    if (wpa_s->conf->ssid->al_enable)
    {
        if (wpa_driver_marvell_set_autolink_secmode(drv, wpa_s->conf->ssid->al_sec) < 0)
        {
            wpa_printf(MSG_INFO, "%s: Set AUTOLINK security mode failed!", __FUNCTION__);
            return -1;
        }
        if (wpa_driver_marvell_set_autolink_ontime(drv, wpa_s->conf->ssid->al_ontime) < 0)
        {
            wpa_printf(MSG_INFO, "%s: Set AUTOLINK time failed!", __FUNCTION__);
            return -1;
        }
        if (wpa_driver_marvell_set_autolink_enable(drv, wpa_s->conf->ssid->al_enable) < 0)
        {
            wpa_printf(MSG_INFO, "%s: Set AUTOLINK Enable failed!", __FUNCTION__);
            return -1;
        }
    }
#endif /* AUTOLINK */

    /* Inform driver that supplicant is running */
    enableWPASup=1;
    if (wpa_driver_marvell_set_WPASupplicant_enable(drv, enableWPASup) < 0)
    {
         wpa_printf(MSG_DEBUG, "%s: Unable to set WPA Supplicant enable to driver.", __FUNCTION__);
         return -1;
    }

    /* Get domain code information */
    if (wpa_driver_marvell_get_domain_code(drv, &domain_code) < 0)
    {
         wpa_printf(MSG_DEBUG, "%s: Unable to get domain code information from driver.", __FUNCTION__);
         return -1;
    }
    switch (domain_code)
    {
    case DOMAIN_CODE_FCC:
        domain_index = 0;
        break;
    case DOMAIN_CODE_IC:
        domain_index = 1;
        break;
    case DOMAIN_CODE_ETSI:
        domain_index = 2;
        break;
    case DOMAIN_CODE_SPAIN:
        domain_index = 3;
        break;
    case DOMAIN_CODE_FRANCE:
        domain_index = 4;
        break;
    case DOMAIN_CODE_MKK:
        domain_index = 5;
        break;
    default:
        // Domain code in FLASH is invalid, by default set domain to FCC
        domain_code = DOMAIN_CODE_FCC;
        domain_index = 0;
        break;            
    }
    wpa_printf(MSG_DEBUG, "%s: domain code=0x%x (index=%d)", __FUNCTION__, domain_code, domain_index);

    default_total_channels = wpa_driver_marvell_domain_get_channel_list(default_chan_list);    

    /* Get STA mode - 11a, 11b, 11g, or auto */
    if (wpa_driver_marvell_get_band(drv, &sta_band) < 0)
    {
         wpa_printf(MSG_DEBUG, "%s: Unable to get band information from driver.", __FUNCTION__);
         return -1;
    }
    wpa_printf(MSG_DEBUG, "%s: band=%d", __FUNCTION__, sta_band);

    /* for WPS PBC */
    drv->pbc_head = drv->pbc_tail = NULL;
    drv->pbc_mode = 0;

    if (wpa_s->conf->min_sleep <= 0)
        wpa_s->conf->min_sleep = 1;
    if (wpa_s->conf->max_sleep <= 0)
        wpa_s->conf->max_sleep = 1;
        
    if (wpa_s->conf->min_sleep > wpa_s->conf->max_sleep)
        wpa_s->conf->min_sleep = wpa_s->conf->max_sleep;
    
    radio_sleep_time = wpa_s->conf->min_sleep;
    
    /* power on radio in case of powering off */
    wpa_driver_marvell_set_radio_on(drv);
    
    return drv;
}


/**
 * wpa_driver_marvell_deinit - Deinitialize WE driver interface
 * @priv: Pointer to private marvell data from wpa_driver_marvell_init()
 *
 * Shut down driver interface and processing of driver events. Free
 * private data buffer if one was allocated in wpa_driver_marvell_init().
 */
void wpa_driver_marvell_deinit(void *priv)
{
    struct wpa_driver_marvell_data *drv = priv;
    struct wpa_supplicant *wpa_s = (struct wpa_supplicant *)drv->ctx;
    int flags, retries;

    wpa_supplicant_disassociate(wpa_s, REASON_DEAUTH_LEAVING);

    /*
     * Clear possibly configured driver parameters in order to make it
     * easier to use the driver after wpa_supplicant has been terminated.
     */
    wpa_driver_marvell_set_bssid(drv, (u8 *) "\x00\x00\x00\x00\x00\x00");

    eloop_unregister_read_sock(drv->event_sock);

    if (wpa_driver_marvell_get_ifflags(drv, &flags) == 0)
    	(void) wpa_driver_marvell_set_ifflags(drv, flags & ~IFF_UP);

    /* disable wpa supplicant flag in driver */
    wpa_driver_marvell_set_WPASupplicant_enable(drv, 0);

    /* sync up driver state to link loss as well */
    wpa_driver_marvell_mlme(drv, wpa_s->own_addr, IW_MLME_LINK_LOSS, 0);

    /* power down radio */
    retries=0;
    while (wpa_driver_marvell_set_radio_off(drv) < 0)
    {
        if (retries++ > 5) break;
        usleep(100000);
    }
    
    close(drv->event_sock);
    close(drv->ioctl_sock);
    if (drv->assoc_req_ies != NULL)
        free(drv->assoc_req_ies);
    if (drv->assoc_resp_ies != NULL)
        free(drv->assoc_resp_ies);
    while (drv->pbc_head != NULL)
    {
        struct pbc_button *tmp;
        tmp = drv->pbc_head->next;
        free(drv->pbc_head);
        drv->pbc_head = tmp;
    }
    free(drv);
}


/**
 * wpa_driver_marvell_scan_timeout - Scan timeout to report scan completion
 * @eloop_ctx: Unused
 * @timeout_ctx: ctx argument given to wpa_driver_marvell_init()
 *
 * This function can be used as registered timeout when starting a scan to
 * generate a scan completed event if the driver does not report this.
 */
static void wpa_driver_marvell_scan_timeout(void *eloop_ctx, void *timeout_ctx)
{
	wpa_printf(MSG_DEBUG, "Scan timeout - try to get results");
	wpa_supplicant_event(timeout_ctx, EVENT_SCAN_RESULTS, NULL);
}


/**
 * wpa_driver_marvell_scan - Request the driver to initiate scan
 * @priv: Pointer to private marvell data from wpa_driver_marvell_init()
 * @ssid: Specific SSID to scan for (ProbeReq) or %NULL to scan for
 *	all SSIDs (either active scan with broadcast SSID or passive
 *	scan
 * @ssid_len: Length of the SSID
 * Returns: 0 on success, -1 on failure
 */
int wpa_driver_marvell_scan(void *priv, const u8 *ssid, size_t ssid_len)
{
    struct wpa_driver_marvell_data *drv = priv;

    API_SCANCMD scanCtr;
    int ret = 0;
    u8 ssid_tmp[33];

    if (ssid_len > IW_ESSID_MAX_SIZE) {
    	wpa_printf(MSG_DEBUG, "%s: too long SSID (%lu)",
    		   __FUNCTION__, (unsigned long) ssid_len);
    	return -1;
    }

    memset(ssid_tmp, 0, 33);
    if (ssid_len > 0)
    {
        memcpy(ssid_tmp, ssid, ssid_len);
        syslog(LOG_INFO, "Start scanning... specific ssid=%s (len=%d)", ssid_tmp, ssid_len);
        wpa_printf(MSG_INFO, "Start scanning... specific ssid=%s (len=%d)", ssid_tmp, ssid_len);
    }
    else
    {
        memcpy(ssid_tmp, "<null>", 6);
        ssid_len = 6;
        syslog(LOG_INFO, "Start scanning... broadcast ssid\n");
        wpa_printf(MSG_INFO, "Start scanning... broadcast ssid");
    }
       
    memset(&scanCtr.ChanList[0], 0, MAX_SCAN_CHANNELS+1);
    scanCtr.ScanType = SCANTYPE_ACTIVE;
    if (wpa_driver_marvell_domain_get_channel_list(scanCtr.ChanList) == 0)
    {
        syslog(LOG_INFO, "%s: no channel list to be scanned", __FUNCTION__);
        wpa_printf(MSG_INFO, "%s: no channel list to be scanned", __FUNCTION__);
        return -1;
    }

    if (iwpriv_ioctl(drv, WC_IOCTL_SET64CHAR_GET64CHAR, WC_PARAM_EXTSCAN, ssid_tmp, ssid_len+1) < 0)
    {
        syslog(LOG_INFO, "Set specific SSID failed.\n");
        wpa_printf(MSG_DEBUG, "Set specific SSID failed.");
        return -1;
    }
    
    if (iwpriv_ioctl(drv, WC_IOCTL_SET2K_GET2K, WC_PARAM_START_SCAN, &scanCtr, sizeof(API_SCANCMD)) < 0)
    {
        syslog(LOG_INFO, "Scan failed.\n");
        wpa_printf(MSG_DEBUG, "Scan failed.");
        return -1;
    }

    return ret;
}


/* Compare function for sorting scan results. Return >0 if @b is considered
 * better. */
static int wpa_scan_result_compar(const void *a, const void *b)
{
	const struct wpa_scan_result *wa = a;
	const struct wpa_scan_result *wb = b;

#if 0
	/* WPA/WPA2 support preferred */
	if ((wb->wpa_ie_len || wb->rsn_ie_len) &&
	    !(wa->wpa_ie_len || wa->rsn_ie_len))
		return 1;
	if (!(wb->wpa_ie_len || wb->rsn_ie_len) &&
	    (wa->wpa_ie_len || wa->rsn_ie_len))
		return -1;

	/* privacy support preferred */
	if ((wa->caps & IEEE80211_CAP_PRIVACY) == 0 &&
	    (wb->caps & IEEE80211_CAP_PRIVACY))
		return 1;
	if ((wa->caps & IEEE80211_CAP_PRIVACY) &&
	    (wb->caps & IEEE80211_CAP_PRIVACY) == 0)
		return -1;

	/* best/max rate preferred if signal level close enough XXX */
	if (wa->maxrate != wb->maxrate && abs(wb->level - wa->level) < 5)
		return wb->maxrate - wa->maxrate;

	/* use freq for channel preference */
#endif

	/* all things being equal, use signal level; if signal levels are
	 * identical, use quality values since some drivers may only report
	 * that value and leave the signal level zero */
	if (wb->level == wa->level)
		return wb->qual - wa->qual;
	return wb->level - wa->level;
}


/**
 * wpa_driver_marvell_get_scan_results - Fetch the latest scan results
 * @priv: Pointer to private marvell data from wpa_driver_marvell_init()
 * @results: Pointer to buffer for scan results
 * @max_size: Maximum number of entries (buffer size)
 * Returns: Number of scan result entries used on success, -1 on
 * failure
 *
 * If scan results include more than max_size BSSes, max_size will be
 * returned and the remaining entries will not be included in the
 * buffer.
 */
int wpa_driver_marvell_get_scan_results(void *priv,
				     struct wpa_scan_result *results,
				     size_t max_size)
{
    struct wpa_driver_marvell_data *drv = priv;
    int ap_num;
    MRVL_SCAN_ENTRY *sitesurvey;
    size_t i, len, sitesurvey_len;

    sitesurvey_len = sizeof(MRVL_SCAN_ENTRY) * MAX_STATION_SCAN;
    sitesurvey = malloc(sitesurvey_len);
       
    memset(sitesurvey, 0, sitesurvey_len);
    memset(results, 0, max_size * sizeof(struct wpa_scan_result));

    wpa_printf(MSG_DEBUG, "%s, max_size=%d", __FUNCTION__, max_size);
    if (iwpriv_ioctl(drv, SIOCGIWSCAN, PRIVATE_GET_SCAN_RESULT, (void *)sitesurvey, sitesurvey_len))
    {
        /* failed */
        syslog(LOG_INFO, "Get scan failed");
        free(sitesurvey);
        return -1;
    }

    ap_num=0;
    len = 0;
    for (i=0; i<MAX_STATION_SCAN; i++)
    {
        if (sitesurvey[i].dirty== 1)
        {
            memcpy(&results[ap_num], &sitesurvey[i].result, sizeof(struct wpa_scan_result));
            ap_num++;
            len += sizeof(struct wpa_scan_result);
#ifdef AUTOLINK
            wpa_printf(MSG_DEBUG, "[%d] SSID=%-32s BSSID="MACSTR", WPA=%d, WPA2=%d, WMM=%d, UAPSD=%d, AL=%d, RSSI=%d, CH=%d", i, 
                    sitesurvey[i].result.ssid, MAC2STR(sitesurvey[i].result.bssid),
                    (sitesurvey[i].wpaEnabled ? 1 : 0), (sitesurvey[i].wpa2Enabled ? 1 : 0),
                    (sitesurvey[i].wmmEnabled ? 1 : 0), (sitesurvey[i].uapsdEnabled? 1 : 0),
                    (sitesurvey[i].autolinkEnabled ? 1 : 0), sitesurvey[i].result.level, sitesurvey[i].result.freq);
#else
            wpa_printf(MSG_DEBUG, "[%d] SSID=%-32s BSSID="MACSTR", WPA=%d, WPA2=%d, WMM=%d, UAPSD=%d, RSSI=%d, CH=%d", i, 
                    sitesurvey[i].result.ssid, MAC2STR(sitesurvey[i].result.bssid),
                    (sitesurvey[i].wpaEnabled ? 1 : 0), (sitesurvey[i].wpa2Enabled ? 1 : 0),
                    (sitesurvey[i].wmmEnabled ? 1 : 0), (sitesurvey[i].uapsdEnabled? 1 : 0),
                    sitesurvey[i].result.level, sitesurvey[i].result.freq);
#endif
        }
    }
    qsort(results, ap_num, sizeof(struct wpa_scan_result), wpa_scan_result_compar);
    wpa_printf(MSG_DEBUG, "Received %lu bytes of scan results (%d BSSes)", (unsigned long) len, ap_num);
    free(sitesurvey);
    
    return ap_num;
}


static int wpa_driver_marvell_get_range(void *priv)
{
	struct wpa_driver_marvell_data *drv = priv;
	struct iw_range *range;
	struct iwreq iwr;
	int minlen;
	size_t buflen;

	/*
	 * Use larger buffer than struct iw_range in order to allow the
	 * structure to grow in the future.
	 */
	buflen = sizeof(struct iw_range) + 500;
	range = malloc(buflen);
	if (range == NULL)
		return -1;
	memset(range, 0, buflen);

	memset(&iwr, 0, sizeof(iwr));
	strncpy(iwr.ifr_name, drv->ifname, IFNAMSIZ);
	iwr.u.data.pointer = (caddr_t) range;
	iwr.u.data.length = buflen;

	minlen = ((char *) &range->enc_capa) - (char *) range +
		sizeof(range->enc_capa);

	if (ioctl(drv->ioctl_sock, SIOCGIWRANGE, &iwr) < 0) {
		perror("ioctl[SIOCGIWRANGE]");
		free(range);
		return -1;
	} else if (iwr.u.data.length >= minlen &&
		   range->we_version_compiled >= 18) {
		wpa_printf(MSG_DEBUG, "SIOCGIWRANGE: WE(compiled)=%d "
			   "WE(source)=%d enc_capa=0x%x",
			   range->we_version_compiled,
			   range->we_version_source,
			   range->enc_capa);
		drv->has_capability = 1;
		drv->we_version_compiled = range->we_version_compiled;
		if (range->enc_capa & IW_ENC_CAPA_WPA) {
			drv->capa.key_mgmt |= WPA_DRIVER_CAPA_KEY_MGMT_WPA |
				WPA_DRIVER_CAPA_KEY_MGMT_WPA_PSK;
		}
		if (range->enc_capa & IW_ENC_CAPA_WPA2) {
			drv->capa.key_mgmt |= WPA_DRIVER_CAPA_KEY_MGMT_WPA2 |
				WPA_DRIVER_CAPA_KEY_MGMT_WPA2_PSK;
		}
		drv->capa.enc |= WPA_DRIVER_CAPA_ENC_WEP40 |
			WPA_DRIVER_CAPA_ENC_WEP104;
		if (range->enc_capa & IW_ENC_CAPA_CIPHER_TKIP)
			drv->capa.enc |= WPA_DRIVER_CAPA_ENC_TKIP;
		if (range->enc_capa & IW_ENC_CAPA_CIPHER_CCMP)
			drv->capa.enc |= WPA_DRIVER_CAPA_ENC_CCMP;
		wpa_printf(MSG_DEBUG, "  capabilities: key_mgmt 0x%x enc 0x%x",
			   drv->capa.key_mgmt, drv->capa.enc);
	} else {
		wpa_printf(MSG_DEBUG, "SIOCGIWRANGE: too old (short) data - "
			   "assuming WPA is not supported");
	}

	free(range);
	return 0;
}


static int wpa_driver_marvell_set_wpa(void *priv, int enabled)
{
	struct wpa_driver_marvell_data *drv = priv;
	wpa_printf(MSG_DEBUG, "%s", __FUNCTION__);

	return wpa_driver_marvell_set_auth_param(drv, IW_AUTH_WPA_ENABLED,
					      enabled);
}


static int wpa_driver_marvell_set_key_ext(void *priv, wpa_alg alg,
				       const u8 *addr, int key_idx,
				       int set_tx, const u8 *seq,
				       size_t seq_len,
				       const u8 *key, size_t key_len)
{
	struct wpa_driver_marvell_data *drv = priv;
       struct wpa_supplicant *wpa_s = (struct wpa_supplicant *)drv->ctx;
	struct iwreq iwr;
	int ret = 0;
	struct iw_encode_ext *ext;

       wpa_printf(MSG_DEBUG, "%s", __FUNCTION__);

#ifdef AUTOLINK
       if (wpa_s->conf->ssid->al_enable)
           return 0;
#endif

	if (seq_len > IW_ENCODE_SEQ_MAX_SIZE) {
		wpa_printf(MSG_DEBUG, "%s: Invalid seq_len %lu",
			   __FUNCTION__, (unsigned long) seq_len);
		return -1;
	}

	ext = malloc(sizeof(*ext) + key_len);
	if (ext == NULL)
		return -1;
	memset(ext, 0, sizeof(*ext) + key_len);
	memset(&iwr, 0, sizeof(iwr));
	strncpy(iwr.ifr_name, drv->ifname, IFNAMSIZ);
	iwr.u.encoding.flags = key_idx + 1;
	if (alg == WPA_ALG_NONE)
		iwr.u.encoding.flags |= IW_ENCODE_DISABLED;
	iwr.u.encoding.pointer = (caddr_t) ext;
	iwr.u.encoding.length = sizeof(*ext) + key_len;

	if (addr == NULL ||
	    memcmp(addr, "\xff\xff\xff\xff\xff\xff", ETH_ALEN) == 0)
		ext->ext_flags |= IW_ENCODE_EXT_GROUP_KEY;
	if (set_tx)
		ext->ext_flags |= IW_ENCODE_EXT_SET_TX_KEY;

	ext->addr.sa_family = ARPHRD_ETHER;
	if (addr)
		memcpy(ext->addr.sa_data, addr, ETH_ALEN);
	else
		memset(ext->addr.sa_data, 0xff, ETH_ALEN);
	if (key && key_len) {
		memcpy(ext + 1, key, key_len);
		ext->key_len = key_len;
	}
	switch (alg) {
	case WPA_ALG_NONE:
		ext->alg = IW_ENCODE_ALG_NONE;
		break;
	case WPA_ALG_WEP:
		ext->alg = IW_ENCODE_ALG_WEP;
		break;
	case WPA_ALG_TKIP:
		ext->alg = IW_ENCODE_ALG_TKIP;
		break;
	case WPA_ALG_CCMP:
		ext->alg = IW_ENCODE_ALG_CCMP;
		break;
	default:
		wpa_printf(MSG_DEBUG, "%s: Unknown algorithm %d",
			   __FUNCTION__, alg);
		free(ext);
		return -1;
	}

	if (seq && seq_len) {
		ext->ext_flags |= IW_ENCODE_EXT_RX_SEQ_VALID;
		memcpy(ext->rx_seq, seq, seq_len);
	}

	if (ioctl(drv->ioctl_sock, SIOCSIWENCODEEXT, &iwr) < 0) {
		ret = errno == EOPNOTSUPP ? -2 : -1;
		if (errno == ENODEV) {
			/*
			 * ndiswrapper seems to be returning incorrect error
			 * code.. */
			ret = -2;
		}

		perror("ioctl[SIOCSIWENCODEEXT]");
	}

	free(ext);
	return ret;
}


/**
 * wpa_driver_marvell_set_key - Configure encryption key
 * @priv: Pointer to private marvell data from wpa_driver_marvell_init()
 * @priv: Private driver interface data
 * @alg: Encryption algorithm (%WPA_ALG_NONE, %WPA_ALG_WEP,
 *	%WPA_ALG_TKIP, %WPA_ALG_CCMP); %WPA_ALG_NONE clears the key.
 * @addr: Address of the peer STA or ff:ff:ff:ff:ff:ff for
 *	broadcast/default keys
 * @key_idx: key index (0..3), usually 0 for unicast keys
 * @set_tx: Configure this key as the default Tx key (only used when
 *	driver does not support separate unicast/individual key
 * @seq: Sequence number/packet number, seq_len octets, the next
 *	packet number to be used for in replay protection; configured
 *	for Rx keys (in most cases, this is only used with broadcast
 *	keys and set to zero for unicast keys)
 * @seq_len: Length of the seq, depends on the algorithm:
 *	TKIP: 6 octets, CCMP: 6 octets
 * @key: Key buffer; TKIP: 16-byte temporal key, 8-byte Tx Mic key,
 *	8-byte Rx Mic Key
 * @key_len: Length of the key buffer in octets (WEP: 5 or 13,
 *	TKIP: 32, CCMP: 16)
 * Returns: 0 on success, -1 on failure
 *
 * This function uses SIOCSIWENCODEEXT by default, but tries to use
 * SIOCSIWENCODE if the extended ioctl fails when configuring a WEP key.
 */
int wpa_driver_marvell_set_key(void *priv, wpa_alg alg,
			    const u8 *addr, int key_idx,
			    int set_tx, const u8 *seq, size_t seq_len,
			    const u8 *key, size_t key_len)
{
	struct wpa_driver_marvell_data *drv = priv;
       struct wpa_supplicant *wpa_s = (struct wpa_supplicant *)drv->ctx;
	struct iwreq iwr;
	int ret = 0;

#ifdef AUTOLINK
       /* if AutoLink is enabled, don't set key */
       if (wpa_s->conf->ssid->al_enable)
           return 0;
#endif

	wpa_printf(MSG_DEBUG, "%s: alg=%d key_idx=%d set_tx=%d seq_len=%lu "
		   "key_len=%lu",
		   __FUNCTION__, alg, key_idx, set_tx,
		   (unsigned long) seq_len, (unsigned long) key_len);

	ret = wpa_driver_marvell_set_key_ext(drv, alg, addr, key_idx, set_tx,
					  seq, seq_len, key, key_len);
	if (ret == 0)
		return 0;

	if (ret == -2 &&
	    (alg == WPA_ALG_NONE || alg == WPA_ALG_WEP)) {
		wpa_printf(MSG_DEBUG, "Driver did not support "
			   "SIOCSIWENCODEEXT, trying SIOCSIWENCODE");
		ret = 0;
	} else {
		wpa_printf(MSG_DEBUG, "Driver did not support "
			   "SIOCSIWENCODEEXT");
		return ret;
	}

	memset(&iwr, 0, sizeof(iwr));
	strncpy(iwr.ifr_name, drv->ifname, IFNAMSIZ);
	iwr.u.encoding.flags = key_idx + 1;
	if (alg == WPA_ALG_NONE)
		iwr.u.encoding.flags |= IW_ENCODE_DISABLED;
	iwr.u.encoding.pointer = (caddr_t) key;
	iwr.u.encoding.length = key_len;

	if (ioctl(drv->ioctl_sock, SIOCSIWENCODE, &iwr) < 0) {
		perror("ioctl[SIOCSIWENCODE]");
		ret = -1;
	}

	if (set_tx && alg != WPA_ALG_NONE) {
		memset(&iwr, 0, sizeof(iwr));
		strncpy(iwr.ifr_name, drv->ifname, IFNAMSIZ);
		iwr.u.encoding.flags = key_idx + 1;
		iwr.u.encoding.pointer = (caddr_t) key;
		iwr.u.encoding.length = 0;
		if (ioctl(drv->ioctl_sock, SIOCSIWENCODE, &iwr) < 0) {
			perror("ioctl[SIOCSIWENCODE] (set_tx)");
			ret = -1;
		}
	}

	return ret;
}


static int wpa_driver_marvell_set_countermeasures(void *priv,
					       int enabled)
{
	struct wpa_driver_marvell_data *drv = priv;
	wpa_printf(MSG_DEBUG, "%s", __FUNCTION__);
	return wpa_driver_marvell_set_auth_param(drv,
					      IW_AUTH_TKIP_COUNTERMEASURES,
					      enabled);
}


static int wpa_driver_marvell_set_drop_unencrypted(void *priv,
						int enabled)
{
	struct wpa_driver_marvell_data *drv = priv;
	wpa_printf(MSG_DEBUG, "%s", __FUNCTION__);
	drv->use_crypt = enabled;
	return wpa_driver_marvell_set_auth_param(drv, IW_AUTH_DROP_UNENCRYPTED,
					      enabled);
}


int wpa_driver_marvell_mlme(void *priv, const u8 *addr, int cmd, int reason_code)
{
	struct wpa_driver_marvell_data *drv = priv;
	struct iwreq iwr;
	struct iw_mlme mlme;
	int ret = 0;

	memset(&iwr, 0, sizeof(iwr));
	strncpy(iwr.ifr_name, drv->ifname, IFNAMSIZ);
	memset(&mlme, 0, sizeof(mlme));
	mlme.cmd = cmd;
	mlme.reason_code = reason_code;
	mlme.addr.sa_family = ARPHRD_ETHER;
	memcpy(mlme.addr.sa_data, addr, ETH_ALEN);
	iwr.u.data.pointer = (caddr_t) &mlme;
	iwr.u.data.length = sizeof(mlme);

	if (ioctl(drv->ioctl_sock, SIOCSIWMLME, &iwr) < 0) {
		perror("ioctl[SIOCSIWMLME]");
		ret = -1;
	}

	return ret;
}


static int wpa_driver_marvell_deauthenticate(void *priv, const u8 *addr,
					  int reason_code)
{
	struct wpa_driver_marvell_data *drv = priv;
	wpa_printf(MSG_DEBUG, "%s", __FUNCTION__);
	return wpa_driver_marvell_mlme(drv, addr, IW_MLME_DEAUTH, reason_code);
}


static int wpa_driver_marvell_disassociate(void *priv, const u8 *addr,
					int reason_code)
{
	struct wpa_driver_marvell_data *drv = priv;
    struct wpa_supplicant *wpa_s = (struct wpa_supplicant *)drv->ctx;	
	wpa_printf(MSG_DEBUG, "%s", __FUNCTION__);
	if (!wpa_s->roaming)
	{
    	return wpa_driver_marvell_mlme(drv, addr, IW_MLME_DISASSOC, reason_code);
    }
    return 0;   
}


static int wpa_driver_marvell_set_gen_ie(void *priv, const u8 *ie,
				      size_t ie_len)
{
	struct wpa_driver_marvell_data *drv = priv;
	struct iwreq iwr;
	int ret = 0;

	memset(&iwr, 0, sizeof(iwr));
	strncpy(iwr.ifr_name, drv->ifname, IFNAMSIZ);
	iwr.u.data.pointer = (caddr_t) ie;
	iwr.u.data.length = ie_len;

	if (ioctl(drv->ioctl_sock, SIOCSIWGENIE, &iwr) < 0) {
		perror("ioctl[SIOCSIWGENIE]");
		ret = -1;
	}

	return ret;
}


static int wpa_driver_marvell_cipher2wext(int cipher)
{
	switch (cipher) {
	case CIPHER_NONE:
		return IW_AUTH_CIPHER_NONE;
	case CIPHER_WEP40:
		return IW_AUTH_CIPHER_WEP40;
	case CIPHER_TKIP:
		return IW_AUTH_CIPHER_TKIP;
	case CIPHER_CCMP:
		return IW_AUTH_CIPHER_CCMP;
	case CIPHER_WEP104:
		return IW_AUTH_CIPHER_WEP104;
	default:
		return 0;
	}
}


static int wpa_driver_marvell_keymgmt2wext(int keymgmt)
{
	switch (keymgmt) {
	case KEY_MGMT_802_1X:
		return IW_AUTH_KEY_MGMT_802_1X;
	case KEY_MGMT_PSK:
		return IW_AUTH_KEY_MGMT_PSK;
	default:
		return 0;
	}
}


static int
wpa_driver_marvell_auth_alg_fallback(struct wpa_driver_marvell_data *drv,
				  struct wpa_driver_associate_params *params)
{
	struct iwreq iwr;
	int ret = 0;

	wpa_printf(MSG_DEBUG, "marvell: Driver did not support "
		   "SIOCSIWAUTH for AUTH_ALG, trying SIOCSIWENCODE");

	memset(&iwr, 0, sizeof(iwr));
	strncpy(iwr.ifr_name, drv->ifname, IFNAMSIZ);
	/* Just changing mode, not actual keys */
	iwr.u.encoding.flags = 0;
	iwr.u.encoding.pointer = (caddr_t) NULL;
	iwr.u.encoding.length = 0;

	/*
	 * Note: IW_ENCODE_{OPEN,RESTRICTED} can be interpreted to mean two
	 * different things. Here they are used to indicate Open System vs.
	 * Shared Key authentication algorithm. However, some drivers may use
	 * them to select between open/restricted WEP encrypted (open = allow
	 * both unencrypted and encrypted frames; restricted = only allow
	 * encrypted frames).
	 */

	if (!drv->use_crypt) {
		iwr.u.encoding.flags |= IW_ENCODE_DISABLED;
	} else {
		if (params->auth_alg & AUTH_ALG_OPEN_SYSTEM)
			iwr.u.encoding.flags |= IW_ENCODE_OPEN;
		if (params->auth_alg & AUTH_ALG_SHARED_KEY)
			iwr.u.encoding.flags |= IW_ENCODE_RESTRICTED;
	}

	if (ioctl(drv->ioctl_sock, SIOCSIWENCODE, &iwr) < 0) {
		perror("ioctl[SIOCSIWENCODE]");
		ret = -1;
	}

	return ret;
}

static int
wpa_driver_marvell_associate(void *priv,
			  struct wpa_driver_associate_params *params)
{
    struct wpa_driver_marvell_data *drv = priv;
    struct wpa_supplicant *wpa_s = (struct wpa_supplicant *)drv->ctx;
    int ret = 0;
    int allow_unencrypted_eapol;
    int value;

    wpa_printf(MSG_DEBUG, "%s: ssid=%s (len=%d)", __FUNCTION__, params->ssid, params->ssid_len);
    if (params->bssid!=0)
        wpa_printf(MSG_DEBUG, "%s: bssid="MACSTR, __FUNCTION__, MAC2STR(params->bssid));

    if (wpa_s->countermeasures)
    {
        wpa_printf(MSG_DEBUG, "%s: countermeasures (%d), stop associating.", 
            __FUNCTION__, wpa_s->countermeasures);
        return -1;
    }
    
    if (wpa_s->roaming)
        wpa_driver_marvell_mlme(drv, wpa_s->own_addr, IW_MLME_LINK_LOSS, 0);

    /*
     * If the driver did not support SIOCSIWAUTH, fallback to
     * SIOCSIWENCODE here.
     */
    if (drv->auth_alg_fallback && (wpa_driver_marvell_auth_alg_fallback(drv, params) < 0))
    	return -1;

    if (wpa_s->conf->ssid->mode == 0)
    {
        if (!params->bssid && (wpa_driver_marvell_set_bssid(drv, NULL) < 0))
    	    return -1;
    }
    
    if (wpa_driver_marvell_set_mode(drv, params->mode) < 0)
    	return -1;

    /* WPS v1.0h: 7.2, if client doesn't include WPS IE in association request, association request must be sent
         without RSN IE or SSN IE */
#if 0
    if (is_wps_configured(wpa_s->conf->ssid))
    {
        u8 *pos;
        u8 ver, req_type;
        
        memset(params->wpa_ie, 0, 32);
    
        params->wpa_ie[0] = 0xdd; /* WPA IE */
        memcpy(&params->wpa_ie[2], "\x00\x50\xf2\x04", 4);
            
        pos = &params->wpa_ie[6];
        ver = MVWPS_WPS_VERSION;
        pos = wps_add_attrib(pos, SC_Version, &ver, 1);
        req_type=0;
        pos = wps_add_attrib(pos, SC_Request_Type, &req_type, 1);
        params->wpa_ie[1] = pos - params->wpa_ie - 2;
        params->wpa_ie_len = params->wpa_ie[1] + 2;
        wpa_printf(MSG_DEBUG, "%s: set wps ie (wps_ie_le=%d)\n", __FUNCTION__, params->wpa_ie_len);
    }
#endif
    
    /* TODO: should consider getting wpa version and cipher/key_mgmt suites
      * from configuration, not from here, where only the selected suite is
      * available */
    if (wpa_driver_marvell_set_gen_ie(drv, params->wpa_ie, params->wpa_ie_len) < 0)
        	return -1;
    
    if (params->wpa_ie == NULL || params->wpa_ie_len == 0)
    	value = IW_AUTH_WPA_VERSION_DISABLED;
    else if (params->wpa_ie[0] == RSN_INFO_ELEM)
    	value = IW_AUTH_WPA_VERSION_WPA2;
    else
    	value = IW_AUTH_WPA_VERSION_WPA;
    if (wpa_driver_marvell_set_auth_param(drv, IW_AUTH_WPA_VERSION, value) < 0)
    	return -1;
    value = wpa_driver_marvell_cipher2wext(params->pairwise_suite);
    if (wpa_driver_marvell_set_auth_param(drv, IW_AUTH_CIPHER_PAIRWISE, value) < 0)
    	return -1;
    value = wpa_driver_marvell_cipher2wext(params->group_suite);
    if (wpa_driver_marvell_set_auth_param(drv, IW_AUTH_CIPHER_GROUP, value) < 0)
    	return -1;
    value = wpa_driver_marvell_keymgmt2wext(params->key_mgmt_suite);
    if (wpa_driver_marvell_set_auth_param(drv, IW_AUTH_KEY_MGMT, value) < 0)
    	return -1;
    value = params->key_mgmt_suite != KEY_MGMT_NONE ||
    	params->pairwise_suite != CIPHER_NONE ||
    	params->group_suite != CIPHER_NONE ||
    	params->wpa_ie_len;
    if (wpa_driver_marvell_set_auth_param(drv, IW_AUTH_PRIVACY_INVOKED, value) < 0)
    	return -1;

    /* Allow unencrypted EAPOL messages even if pairwise keys are set when
     * not using WPA. IEEE 802.1X specifies that these frames are not
     * encrypted, but WPA encrypts them when pairwise keys are in use. */
    if (params->key_mgmt_suite == KEY_MGMT_802_1X ||
        params->key_mgmt_suite == KEY_MGMT_PSK)
    	allow_unencrypted_eapol = 0;
    else
    	allow_unencrypted_eapol = 1;

    if (wpa_driver_marvell_set_auth_param(drv, IW_AUTH_RX_UNENCRYPTED_EAPOL,
    				   allow_unencrypted_eapol) < 0)
    	return -1;
    if (params->freq && wpa_driver_marvell_set_freq(drv, params->freq) < 0)
    	return -1;
    if (wpa_driver_marvell_set_ssid(drv, params->ssid, params->ssid_len) < 0)
    	return -1;
    
    if (params->bssid && (wpa_driver_marvell_set_bssid(drv, params->bssid) < 0))
    	return -1;

    if (wpa_s->conf->ssid->mode == 1) 
        return 0; /* Ad-Hoc mode - join handling already in driver */

    /* Kick off join command */
    if (iwpriv_ioctl(drv, WC_IOCTL_SETNONE_GETNONE, WC_PARAM_START_JOIN, NULL, 0) < 0)
    {
        syslog(LOG_INFO, "Failed to send join cmd to driver\n");
        wpa_printf(MSG_DEBUG, "Failed to send join cmd to driver\n");
        ret = -1;
    }
    else
    {
        if (params->bssid !=0)
        {
            syslog(LOG_INFO, "Start joining...bssid="MACSTR"\n", MAC2STR(params->bssid));
            wpa_printf(MSG_DEBUG, "Start joining...");        
            memcpy(wpa_s->bssid, params->bssid, ETH_ALEN);
        }
    }
    return ret;
}


static int wpa_driver_marvell_set_auth_alg(void *priv, int auth_alg)
{
	struct wpa_driver_marvell_data *drv = priv;
	int algs = 0, res;

	if (auth_alg & AUTH_ALG_OPEN_SYSTEM)
		algs |= IW_AUTH_ALG_OPEN_SYSTEM;
	if (auth_alg & AUTH_ALG_SHARED_KEY)
		algs |= IW_AUTH_ALG_SHARED_KEY;
	if (auth_alg & AUTH_ALG_LEAP)
		algs |= IW_AUTH_ALG_LEAP;
	if (algs == 0) {
		/* at least one algorithm should be set */
		algs = IW_AUTH_ALG_OPEN_SYSTEM;
	}

	res = wpa_driver_marvell_set_auth_param(drv, IW_AUTH_80211_AUTH_ALG,
					     algs);
	drv->auth_alg_fallback = res == -2;
	return res;
}


/**
 * wpa_driver_marvell_set_mode - Set wireless mode (infra/adhoc), SIOCSIWMODE
 * @priv: Pointer to private marvell data from wpa_driver_marvell_init()
 * @mode: 0 = infra/BSS (associate with an AP), 1 = adhoc/IBSS
 * Returns: 0 on success, -1 on failure
 */
static int wpa_driver_marvell_set_mode(void *priv, int mode)
{
	struct wpa_driver_marvell_data *drv = priv;
	struct iwreq iwr;
	int ret = 0;

	memset(&iwr, 0, sizeof(iwr));
	strncpy(iwr.ifr_name, drv->ifname, IFNAMSIZ);
	iwr.u.mode = mode ? IW_MODE_ADHOC : IW_MODE_INFRA;

	if (ioctl(drv->ioctl_sock, SIOCSIWMODE, &iwr) < 0) {
		perror("ioctl[SIOCSIWMODE]");
		ret = -1;
	}

	return ret;
}


static int wpa_driver_marvell_pmksa(struct wpa_driver_marvell_data *drv,
				 u32 cmd, const u8 *bssid, const u8 *pmkid)
{
	struct iwreq iwr;
	struct iw_pmksa pmksa;
	int ret = 0;

       wpa_printf(MSG_DEBUG, "%s", __FUNCTION__);

	memset(&iwr, 0, sizeof(iwr));
	strncpy(iwr.ifr_name, drv->ifname, IFNAMSIZ);
	memset(&pmksa, 0, sizeof(pmksa));
	pmksa.cmd = cmd;
	pmksa.bssid.sa_family = ARPHRD_ETHER;
	if (bssid)
		memcpy(pmksa.bssid.sa_data, bssid, ETH_ALEN);
	if (pmkid)
		memcpy(pmksa.pmkid, pmkid, IW_PMKID_LEN);
	iwr.u.data.pointer = (caddr_t) &pmksa;
	iwr.u.data.length = sizeof(pmksa);

	if (ioctl(drv->ioctl_sock, SIOCSIWPMKSA, &iwr) < 0) {
		if (errno != EOPNOTSUPP)
			perror("ioctl[SIOCSIWPMKSA]");
		ret = -1;
	}

	return ret;
}


static int wpa_driver_marvell_add_pmkid(void *priv, const u8 *bssid,
				     const u8 *pmkid)
{
	struct wpa_driver_marvell_data *drv = priv;
	return wpa_driver_marvell_pmksa(drv, IW_PMKSA_ADD, bssid, pmkid);
}


static int wpa_driver_marvell_remove_pmkid(void *priv, const u8 *bssid,
		 			const u8 *pmkid)
{
	struct wpa_driver_marvell_data *drv = priv;
	return wpa_driver_marvell_pmksa(drv, IW_PMKSA_REMOVE, bssid, pmkid);
}


static int wpa_driver_marvell_flush_pmkid(void *priv)
{
	struct wpa_driver_marvell_data *drv = priv;
	return wpa_driver_marvell_pmksa(drv, IW_PMKSA_FLUSH, NULL, NULL);
}


static int wpa_driver_marvell_get_capa(void *priv, struct wpa_driver_capa *capa)
{
	struct wpa_driver_marvell_data *drv = priv;
	if (!drv->has_capability)
		return -1;
	memcpy(capa, &drv->capa, sizeof(*capa));
	return 0;
}


static int wpa_driver_marvell_alternative_ifindex(struct wpa_driver_marvell_data *drv,
					const char *ifname)
{
	if (ifname == NULL) {
		drv->ifindex2 = -1;
		return 0;
	}

	drv->ifindex2 = if_nametoindex(ifname);
	if (drv->ifindex2 <= 0)
		return -1;

	wpa_printf(MSG_DEBUG, "Added alternative ifindex %d (%s) for "
		   "wireless events", drv->ifindex2, ifname);

	return 0;
}


const struct wpa_driver_ops wpa_driver_marvell_ops = {
	.name = "marvell",
	.desc = "Marvell WPA supplicant driver",
	.get_bssid = wpa_driver_marvell_get_bssid,
	.get_ssid = wpa_driver_marvell_get_ssid,
	.set_wpa = wpa_driver_marvell_set_wpa,
	.set_key = wpa_driver_marvell_set_key,
	.set_countermeasures = wpa_driver_marvell_set_countermeasures,
	.set_drop_unencrypted = wpa_driver_marvell_set_drop_unencrypted,
	.scan = wpa_driver_marvell_scan,
	.get_scan_results = wpa_driver_marvell_get_scan_results,
	.deauthenticate = wpa_driver_marvell_deauthenticate,
	.disassociate = wpa_driver_marvell_disassociate,
	.associate = wpa_driver_marvell_associate,
	.set_auth_alg = wpa_driver_marvell_set_auth_alg,
	.init = wpa_driver_marvell_init,
	.deinit = wpa_driver_marvell_deinit,
	.add_pmkid = wpa_driver_marvell_add_pmkid,
	.remove_pmkid = wpa_driver_marvell_remove_pmkid,
	.flush_pmkid = wpa_driver_marvell_flush_pmkid,
	.get_capa = wpa_driver_marvell_get_capa,
};
