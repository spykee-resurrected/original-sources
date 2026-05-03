/*
 * Copyright (c) 2000-2005 by Marvell International Ltd.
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
*
*/
#ifndef MVWLAN_WEXT_H
#define MVWLAN_WEXT_H

/* New wireless extensions API - SET/GET convention (even ioctl numbers are
 * root only)
 */

#define SUBCMD_OFFSET    4
/** PRIVATE CMD ID */
#define WC_IOCTL_SETWPAIE          (SIOCIWFIRSTPRIV + 0)
#define WC_IOCTL_CISDUMP           (SIOCIWFIRSTPRIV + 1)
#define WC_IOCTL_MANFCMD           (SIOCIWFIRSTPRIV + 2)
#define WC_IOCTL_REGRDWR           (SIOCIWFIRSTPRIV + 3)
#define WC_IOCTL_HOSTCMD           (SIOCIWFIRSTPRIV + 4)
#define WC_IOCTL_HOSTSLEEPCFG      (SIOCIWFIRSTPRIV + 6)

#define WC_IOCTL_SETONEINT_GETONEINT     (SIOCIWFIRSTPRIV + 7)
#define _SETONEINT_GETONEINT_            IW_PRIV_TYPE_INT | IW_PRIV_SIZE_FIXED | 1, \
                                         IW_PRIV_TYPE_INT | IW_PRIV_SIZE_FIXED | 1
enum {
       WC_PARAM_NF,
       WC_PARAM_RSSI,
       WC_PARAM_THRUPUT,
       WC_PARAM_ENABLE11D,
       WC_PARAM_ADHOCGRATE,
       WC_PARAM_ATIMGEN,
       WC_PARAM_NULLGEN,
       WC_PARAM_SUBCMD_SET_PRESCAN,
       WC_PARAM_ADHOCCSET
};

#define WC_IOCTL_SETNONE_GETNONE   (SIOCIWFIRSTPRIV + 8)
#define _SETNONE_GETNONE_          IW_PRIV_TYPE_NONE, \
                                   IW_PRIV_TYPE_NONE
enum {
       WC_PARAM_START_JOIN,
       WC_PARAM_BSS_START,
       WC_PARAM_SET_DEFAULT,
       WC_PARAM_DEAUTH,
       WC_PARAM_RADIOON,
       WC_PARAM_RADIOOFF,
       WC_PARAM_REMOVEADHOCAES,
       WC_PARAM_ADHOCSTOP,
       WC_PARAM_CIPHERTEST,
       WC_PARAM_CRYPTOTEST,
       WC_PARAM_REASSOCIATIONAUTO,
       WC_PARAM_REASSOCIATIONUSER,
       WC_PARAM_WLANIDLEON,
       WC_PARAM_WLANIDLEOFF,
#ifdef AUTOLINK
       WC_PARAM_AUTOLINK_START,
#endif
       WC_PARAM_WPS_PUSH_BUTTON
};

#define WC_IOCTL_GETLOG             (SIOCIWFIRSTPRIV + 9)
#define GETLOG_BUFSIZE  300


#define WC_IOCTL_SETCONF_GETCONF    (SIOCIWFIRSTPRIV + 10)
enum {
       WC_PARAM_MFG_DATA_CONFIG,
       WC_PARAM_BG_SCAN_CONFIG,
       WC_PARAM_WMM_ACK_POLICY,
       WC_PARAM_WMM_PARA_IE,
       WC_PARAM_WMM_ACK_POLICY_PRIO,
       WC_SUBPARAM_WLANGET_CAL_DATA_EXT,
       WC_SUBPARAM_SET_CAL_DATA_EXT
};

#define WC_IOCTL_SCAN_TYPE          (SIOCIWFIRSTPRIV + 11)

#define WC_IOCTL_SET2K_GET2K        (SIOCIWFIRSTPRIV + 13)
#define _SET2K_GET2K_               IW_PRIV_TYPE_BYTE | 2000, \
                                    IW_PRIV_TYPE_BYTE | 2000
enum {
       WC_PARAM_START_SCAN,
       WC_PARAM_SET_BGS_CONFIG,
       WC_PARAM_GET_BGS_CONFIG,
       WC_PARAM_SET_USER_SCAN,
       WC_PARAM_GET_SCAN_TABLE,
       WC_PARAM_SET_MRVL_TLV,
       WC_PARAM_GET_ASSOC_RSP,
       WC_PARAM_ADDTS_REQ,
       WC_PARAM_DELTS_REQ,
       WC_PARAM_QUEUE_CONFIG,
       WC_PARAM_QUEUE_STATS
};

#define WC_IOCTL_SETNONE_GETONEINT    (SIOCIWFIRSTPRIV + 15)
#define _SETNONE_GETONEINT_           IW_PRIV_TYPE_NONE, \
                                      IW_PRIV_TYPE_INT | IW_PRIV_SIZE_FIXED | 1
enum {
       WC_PARAM_GET_IBSS,
       WC_PARAM_GET_AUTHTYPE,
       WC_PARAM_GET_BAND,
       WC_PARAM_GET_PREAMBLE,
       WC_PARAM_GET_BEACON,
       WC_PARAM_GET_DTIM,
#ifdef AUTOLINK
       WC_PARAM_AUTOLINK_GET_ENABLE,
       WC_PARAM_AUTOLINK_GET_SECURITY_MODE,
       WC_PARAM_AUTOLINK_GET_TIME,
       WC_PARAM_AUTOLINK_GET_STATUS,
#endif
       WC_PARAM_GET_PSMODE,
       WC_PARAM_GET_WMM,
       WC_PARAM_GET_TRIGGER_INTERVAL,
       WC_PARAM_GET_TRIGGER_OFFSET,
       WC_PARAM_GET_EOSP_TIMEOUT,
       WC_PARAM_GETREGION,
       WC_PARAM_GET_LISTEN_INTERVAL,
       WC_PARAM_GET_MULTIPLE_DTIM,
       WC_PARAM_GETBCNAVG,
       WC_PARAM_GETSCANTIME,
       WC_PARAM_GET_WPASUPPLICANT,
       WC_PARAM_GET_LINK_LOSS_TIME,
       WC_PARAM_GET_BGS_ENABLE,
       WC_PARAM_GET_RSSI_TRIGGER,
       WC_PARAM_GET_TX_FAIL_TRIGGER,
       WC_PARAM_GET_RX_FAIL_TRIGGER,
       WC_PARAM_GET_CALL_STATUS,
       WC_PARAM_GET_DOMAIN,
       WC_PARAM_GET_TRIG_DELAY,
       WC_PARAM_GET_ANY_HIDDEN_AP,
       WC_PARAM_GET_ITO_TIME
};

#define WC_IOCTL_SET10CHAR_GETNONE   (SIOCIWFIRSTPRIV + 16)
#define _SET10CHAR_GETNONE           IW_PRIV_TYPE_CHAR | 10, \
                                     IW_PRIV_TYPE_NONE
enum {
       WC_PARAM_SET_ADHOC_CH,
       WC_PARAM_11H_CHANSWANN
};

#define WC_IOCTL_SETNONE_GET10CHAR     (SIOCIWFIRSTPRIV + 17)
#define _SETNONE_GET10CHAR_            IW_PRIV_TYPE_NONE, \
                                       IW_PRIV_TYPE_CHAR | 10
enum {
       WC_PARAM_GET_ADHOC_CH
};

#define WC_IOCTL_REGCFRDWR             (SIOCIWFIRSTPRIV + 18)

#define WC_IOCTL_SETNONE_GET12CHAR     (SIOCIWFIRSTPRIV + 19)
#define _SETNONE_GET12CHAR_            IW_PRIV_TYPE_NONE, \
                                       IW_PRIV_TYPE_CHAR | 12
enum {
       WC_PARAM_SUBCMD_GETRXANTENNA,
       WC_PARAM_SUBCMD_GETTXANTENNA,
       WC_PARAM_GET_TSF
};

#define WC_IOCTL_SET128CHAR_GETNONE    (SIOCIWFIRSTPRIV + 20)
#define _SET128CHAR_GETNONE_           IW_PRIV_TYPE_CHAR | 128, \
                                       IW_PRIV_TYPE_NONE
enum {
       WC_PARAM_SET_TXRATE,
       WC_PARAM_SET_RSNMODE,
       WC_PARAM_SET_PASSPHRASE,
       WC_PARAM_SET_HEXPSK,
       WC_PARAM_SET_RESTRICTED_BSSID,
       WC_PARAM_SET_BASIC_RATE,
       WC_PARAM_SET_WMM_ACK_POLICY,
       WC_PARAM_SET_UAPSD_STATUS,
       WC_PARAM_SETADHOCAES
};

#define WC_IOCTL_SETNONE_GET128CHAR    (SIOCIWFIRSTPRIV + 21)
#define _SETNONE_GET128CHAR_           IW_PRIV_TYPE_NONE, \
                                       IW_PRIV_TYPE_CHAR | 128
enum {
       WC_PARAM_VERSION,
       WC_PARAM_GET_TXRATE,
       WC_PARAM_GET_RSNMODE,
       WC_PARAM_GET_PASSPHRASE,
       WC_PARAM_GET_HEXPSK,
       WC_PARAM_GET_RESTRICTED_BSSID,
       WC_PARAM_GET_BASIC_RATE,
       WC_PARAM_GET_WMM_ACK_POLICY,
       WC_PARAM_GET_WMM_INFO,
       WC_PARAM_GET_UAPSD_STATUS,
       WC_PARAM_GET_GROUPKEY,
       WC_PARAM_GET_PAIRKEY,
       WC_PARAM_GETADHOCAES
};

#define WC_IOCTL_SETINT_GETINT          (SIOCIWFIRSTPRIV + 23)
#define _SETINT_GETINT_                 IW_PRIV_TYPE_INT | 1, \
                                        IW_PRIV_TYPE_INT | 1
enum {
       WC_PARAM_11H_SETLOCALPOWER,
       WC_PARAM_LISTENINTRVL,
       WC_PARAM_FW_WAKEUP_METHOD,
       WC_SUBPARAM_WAKEUP_FW_UNCHANGED,
       WC_SUBPARAM_WAKEUP_FW_THRU_INTERFACE,
       WC_SUBPARAM_WAKEUP_FW_THRU_GPIO,
       WC_PARAM_TXCONTROL,
       WC_PARAM_NULLPKTINTERVAL
};

#define WC_IOCTL_SETONEINT_GETNONE      (SIOCIWFIRSTPRIV + 24)
#define _SETONEINT_GETNONE_             IW_PRIV_TYPE_INT | IW_PRIV_SIZE_FIXED | 1, \
                                        IW_PRIV_TYPE_NONE
enum {
       WC_PARAM_SET_IBSS,
       WC_PARAM_SET_AUTHTYPE,
       WC_PARAM_SET_BAND,
       WC_PARAM_SET_PREAMBLE,
       WC_PARAM_SET_BEACON,
       WC_PARAM_SET_DTIM,
#ifdef AUTOLINK
       WC_PARAM_AUTOLINK_SET_ENABLE,
       WC_PARAM_AUTOLINK_SET_SECURITY_MODE,
       WC_PARAM_AUTOLINK_SET_TIME,
#endif
       WC_PARAM_SET_PSMODE,
       WC_PARAM_SET_WMM,
       WC_PARAM_SET_TRIGGER_INTERVAL,
       WC_PARAM_SET_TRIGGER_OFFSET,
       WC_PARAM_SET_EOSP_TIMEOUT,
       WC_PARAM_SUBCMD_SETRXANTENNA,
       WC_PARAM_SUBCMD_SETTXANTENNA,
       WC_PARAM_SUBCMD_LOOPBACK,
       WC_PARAM_SETAUTHALG,
       WC_PARAM_SETENCRYPTIONMODE,
       WC_PARAM_SETREGION,
       WC_PARAM_SET_LISTEN_INTERVAL,
       WC_PARAM_SET_MULTIPLE_DTIM,
       WC_PARAM_SETBCNAVG,
       WC_PARAM_SETDATAAVG,
       WC_PARAM_SETSCANTIME,
       WC_PARAM_SET_WPASUPPLICANT,
       WC_PARAM_SET_LINK_LOSS_TIME,
       WC_PARAM_SET_BGS_ENABLE,
       WC_PARAM_SET_RSSI_TRIGGER,
       WC_PARAM_SET_TX_FAIL_TRIGGER,
       WC_PARAM_SET_RX_FAIL_TRIGGER,
       WC_PARAM_SET_CALL_STATUS,
       WC_PARAM_SET_DOMAIN,
       WC_PARAM_SET_TRIG_DELAY,
       WC_PARAM_SET_ITO_TIME
};

#define WC_IOCTL_SET64CHAR_GET64CHAR    (SIOCIWFIRSTPRIV + 25)
#define _SET64CHAR_GET64CHAR_           IW_PRIV_TYPE_CHAR | 64, \
                                        IW_PRIV_TYPE_CHAR | 64
enum {
       WC_PARAM_EXTSCAN,
       WC_PARAM_SLEEPPARAMS,
       WC_PARAM_BCA_TIMESHARE,
       WC_PARAM_11H_REQUESTTPC,
       WC_PARAM_11H_SETPOWERCAP,
       WC_PARAM_SCAN_MODE,
       WC_PARAM_GET_ADHOC_STATUS,
       WC_PARAM_SET_GEN_IE,
       WC_PARAM_GET_GEN_IE,
       WC_PARAM_REASSOCIATE,
       WC_PARAM_MEASREQ,
       WC_PARAM_WMM_QUEUE_STATUS
};

#define WC_IOCTL_DEEPSLEEP              (SIOCIWFIRSTPRIV + 27)
enum {
       WC_SUBPARAM_DEEP_SLEEP_ENABLE,
       WC_SUBPARAM_DEEP_SLEEP_DISABLE
};

#define WC_IOCTL_SET16INT_GET16INT      (SIOCIWFIRSTPRIV + 29)
#define _SET16INT_GET16INT_             IW_PRIV_TYPE_INT | 16, \
                                        IW_PRIV_TYPE_INT | 16
enum {
       WC_PARAM_TPCCFG,
       WC_PARAM_POWERCFG,
       WC_PARAM_AUTO_FREQ_SET,
       WC_PARAM_AUTO_FREQ_GET,
       WC_PARAM_LED_GPIO_CTRL,
       WC_PARAM_SCANPROBES,
       WC_PARAM_SLEEP_PERIOD,
       WC_PARAM_ADAPT_RATESET,
       WC_PARAM_INACTIVITY_TIMEOUT,
       WC_PARAM_SNR,
       WC_PARAM_GET_RATE,
       WC_PARAM_GET_RXINFO,
       WC_PARAM_SET_ATIM_WINDOW,
       WC_PARAM_BEACON_INTERVAL,
       WC_PARAM_BGSCFG
};

#define WC_IOCTL_CMD52RDWR            (SIOCIWFIRSTPRIV + 30)
#define WC_IOCTL_CMD53RDWR            (SIOCIWFIRSTPRIV + 31)
enum {
       WC_SUBPARAM_CMD53BUFLEN
};

/* For wireless send event */
#ifdef AUTOLINK
#define WLSYSLOG_MSG_AUTOLINK_DONE         "AUTOLINK_DONE"
#define WLSYSLOG_MSG_AUTOLINK_SUCCESS      "AUTOLINK_SUCCESS"
#define WLSYSLOG_MSG_AUTOLINK_FAIL         "AUTOLINK_FAIL"
#endif
#define WLSYSLOG_MSG_ROAM_REQUEST_TX       "MLME_ROAM_REQUEST (TX FAIL)"
#define WLSYSLOG_MSG_ROAM_REQUEST_RX       "MLME_ROAM_REQUEST (RX FAIL)"
#define WLSYSLOG_MSG_ROAM_REQUEST_RSSI     "MLME_ROAM_REQUEST (RSSI LOW)"
#define WLSYSLOG_MSG_WPS_PBC_REQUEST       "MLME_WPS_PBC_REQUEST"
#define WLSYSLOG_MSG_MIC_FAILURE_UNICAST   "MLME-MICHAELMICFAILURE.indication unicast "
#define WLSYSLOG_MSG_MIC_FAILURE_MULTICAST "MLME-MICHAELMICFAILURE.indication multicast "
#define WLSYSLOG_MSG_KEYPAD_PRESSED          "MLME_KEYPAD_PRESSED"

#define PRIVATE_GET_SCAN_RESULT     SIOCGIWSCAN

#define IW_MLME_LINK_LOSS   1000
#define IW_MLME_LINK_UP     1001

#ifdef AUTOLINK
extern int wpa_driver_marvell_set_autolink_enable(void *priv, int ALEnable);
extern int wpa_driver_marvell_set_autolink_secmode(void *priv, int ALSecMode);
extern int wpa_driver_marvell_set_autolink_ontime(void *priv, int ALOnTime);
extern int wpa_driver_marvell_start_autolink(void *priv);
extern int wpa_driver_marvell_get_autolink_status(void *priv, int *pALStatus);
#endif

extern int wpa_driver_marvell_set_bgs_config(void *priv, void *bgs);
extern int wpa_driver_marvell_get_bgs_config(void *priv, void *bgs);
extern int wpa_driver_marvell_domain_validate_channel(u8 ch);
extern int wpa_driver_marvell_get_rssi_trigger(void *priv, int *rssi_trig);
extern int wpa_driver_marvell_mlme(void *priv, const u8 *addr, int cmd, int reason_code);
extern int wpa_driver_marvell_wps_validate_session_overlap(void *priv, struct wpa_scan_result *results, int num, 
    struct wpa_ssid *group, struct wpa_ssid **wps_selected_ssid,  struct wpa_scan_result **wps_selected);
extern int wpa_driver_marvell_wps_auto_find_pin_ap(void *priv, struct wpa_ssid *ssid, struct wpa_scan_result *bss);
extern struct wpa_blacklist * wps_pin_blacklist_get(void *priv, const u8 *bssid);
extern int wps_pin_blacklist_add(void *priv, const u8 *bssid);
void wps_pin_blacklist_clear(void *priv);


#endif /* MVWLAN_WEXT_H */
