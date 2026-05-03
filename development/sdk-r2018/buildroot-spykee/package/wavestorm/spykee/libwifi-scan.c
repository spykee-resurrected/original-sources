/* This file is released under the GPL license.
 *     Copyright (c) 1997-2004 Jean Tourrilhes <jt@hpl.hp.com>
 */

#include <iwlib.h>
#include "wifi-scan.h"
#include "log.h"
#include <cfg.h>

static int get_scanning_info(int skfd, char *ifname, struct wifi_scan **scan);
static void get_ie_wpa(unsigned char * iebuf, int buflen, int *flags);
static inline void get_scanning_token( struct iw_event * event, struct iw_range * iw_range, struct wifi_scan **scan);

static void get_ie_wpa(unsigned char * iebuf, int buflen, int *flags) {
        int ielen = iebuf[1] + 2;
        int offset = 2;	/* Skip the IE id, and the length. */
        unsigned char wpa1_oui[3] = {0x00, 0x50, 0xf2};
        unsigned char wpa2_oui[3] = {0x00, 0x0f, 0xac};
        unsigned char *wpa_oui;
        int i;
        uint16_t cnt = 0;

        if( ielen > buflen )
                ielen = buflen;

        switch( iebuf[0] ) {
            case 0x30:		/* WPA2 */
                /* Check if we have enough data */
                if(ielen < 4) {
                    log_msg( LOG_DEBUG, "not enough data");
                    return;
                }
                wpa_oui = wpa2_oui;
                break;
            case 0xdd:		/* WPA or else */
                wpa_oui = wpa1_oui;
                /* Not all IEs that start with 0xdd are WPA. 
                 * So check that the OUI is valid. */
                if((ielen < 8) || ((memcmp(&iebuf[offset], wpa_oui, 3) != 0) && (iebuf[offset+3] == 0x01))) {
                        log_msg( LOG_DEBUG, "non valid OUI" );
                        return;
                }
                offset += 4;
                break;
            default:
                return;
        }

        /* Remove WEP flag */
        (*flags) &= ~(WS_SEC_WEP);

        offset += 6;

        /* Check if we are done */
        if(ielen < (offset + 2))  {
                log_msg( LOG_DEBUG, "1 we are done" );
                return;
        }

        /* Otherwise, we have some number of pairwise ciphers. */
        cnt = iebuf[offset] | (iebuf[offset + 1] << 8);
        offset += 2 + 4*cnt;

        /* Check if we are done */
        if(ielen < (offset + 2)) {
                log_msg( LOG_DEBUG, "2 we are done" );
                return;
        }

        /* Now, we have authentication suites. */
        cnt = iebuf[offset] | (iebuf[offset + 1] << 8);
        offset += 2;

        if(ielen < (offset + 4*cnt)) {
                log_msg( LOG_DEBUG, "3 we are done" );
                return;
        }

        for(i = 0; i < cnt; i++)    {
            if(memcmp(&iebuf[offset], wpa_oui, 3) == 0) {
                if ( iebuf[offset+3] == IW_AUTH_KEY_MGMT_802_1X ) {
                    if ( iebuf[0] == 0x30 )
                        (*flags) |= WS_SEC_WPA2_EAP;
                    else if ( iebuf[0] == 0xdd )
                        (*flags) |= WS_SEC_WPA_EAP;
                }

                if ( iebuf[offset+3] == IW_AUTH_KEY_MGMT_PSK ) {
                    if ( iebuf[0] == 0x30 )
                        (*flags) |= WS_SEC_WPA2_PSK;
                    else if ( iebuf[0] == 0xdd )
                        (*flags) |= WS_SEC_WPA_PSK;
                }
            }
            offset+=4;
        }

    return;
}
 
static inline void get_scanning_token(
    	struct iw_event * event,	/* Extracted token */
    	struct iw_range * iw_range,	/* Range info */
        struct wifi_scan **scan) {
    
    char buffer[128];	/* Temporary buffer */

    /* Now, let's decode the event */
    switch(event->cmd) {
       case SIOCGIWAP:
            {
                struct wifi_scan *ws;
                iw_saether_ntop( &event->u.ap_addr, buffer);
                ws = (struct wifi_scan *) calloc( 1, sizeof(struct wifi_scan) );
                ws->next = *scan;
                (*scan) = ws;
                (*scan)->bssid = strdup( buffer );
            }
            break;
       case SIOCGIWFREQ:
            {
                 double	freq; /* Frequency/channel */
                 freq = iw_freq2float(&(event->u.freq));
                 if ( freq < KILO )
                    (*scan)->channel = (int) freq;
            }
            break;
       case SIOCGIWMODE:
            /* Note : event->u.mode is unsigned, no need to check <= 0 */
            if ( event->u.mode >= IW_NUM_OPER_MODE )
                 event->u.mode = IW_NUM_OPER_MODE;
            if ( event->u.mode == 1 )
                (*scan)->flags |= WS_MODE_ADHOC;
            break;
       case SIOCGIWESSID:
            {
                 char essid[IW_ESSID_MAX_SIZE+1];
                 memset(essid, '\0', sizeof(essid));
                 if((event->u.essid.pointer) && (event->u.essid.length))
                      memcpy(essid, event->u.essid.pointer, event->u.essid.length);
                 (*scan)->ssid = strdup( essid );
            }
            break;
       case SIOCGIWENCODE:
            {
                 unsigned char	key[IW_ENCODING_TOKEN_MAX];
                 if(event->u.data.pointer)
                     memcpy(key, event->u.data.pointer, event->u.data.length);
                 else
                     event->u.data.flags |= IW_ENCODE_NOKEY;
                 if( !(event->u.data.flags & IW_ENCODE_DISABLED)) {
                    (*scan)->flags |= WS_SEC_WEP; 
                 }
            }
            break;
       case IWEVQUAL:
            {
                if ( ( event->u.qual.updated & IW_QUAL_DBM)
                    || (event->u.qual.level > iw_range->max_qual.level) ) {
                   if(!(event->u.qual.updated & IW_QUAL_LEVEL_INVALID))
                        (*scan)->signal = event->u.qual.level - 0x100;
                    else
                        (*scan)->signal = 0;
                }
                else
                    (*scan)->signal = 0;
            }
            break;
       case IWEVGENIE:
            {
                    unsigned char *buffer;
                    int buflen;
                    int offset = 0;
                    /* Informations Elements are complex, let's do only some of them */
                    buffer = event->u.data.pointer;
                    buflen = event->u.data.length;

                    /* Loop on each IE, each IE is minimum 2 bytes */
                    while(offset <= (buflen - 2)) {
                        /* Check IE type */
                        switch(buffer[offset]) {
                            case 0xdd:	/* WPA1 (and other) */
                            case 0x30:	/* WPA2 */
                                get_ie_wpa(buffer + offset, buflen, &((*scan)->flags) );
                                break;
                            default:
                                /* unknown IE */
                                break;
                        }
                        /* Skip over this IE to the next one in the list. */
                        offset += buffer[offset+5] + 2;
                    }
            }
            break;
       case SIOCGIWRATE:
       case IWEVCUSTOM:
       default:
            break;
  } /* switch */
}

struct wifi_scan *wifi_get_networks(void) {
    int skfd;
    int ret = 0;
    struct wifi_scan *wifi_list = NULL;
    char *wifi_if;

    wifi_if = cfg_get("wifi_if");

    if ( wifi_if == NULL ) {
        return NULL;
    }

    /* Create a channel to the NET kernel. */
    if((skfd = iw_sockets_open()) < 0) {
        free( wifi_if );
        perror("socket");
        return NULL;
    }

    ret = get_scanning_info( skfd, wifi_if, &wifi_list);

    iw_sockets_close(skfd);
    
    free( wifi_if );

    return wifi_list;
}

static int get_scanning_info(int skfd, char *ifname, struct wifi_scan **scan) {
        struct iwreq wrq;
        struct iw_scan_req scanopt; /* Options for 'set' */
        int scanflags = 0; /* Flags for scan */
        unsigned char *	buffer = NULL; /* Results */
        int buflen = IW_SCAN_MAX_DATA; /* Min for compat WE<17 */
        struct iw_range	range;
        int has_range;
        struct timeval tv; /* Select timeout */
        int timeout = 15000000; /* 15s */

        /* Get range stuff */
        has_range = (iw_get_range_info(skfd, ifname, &range) >= 0);

        /* Check if the interface could support scanning. */
        if(( !has_range) || (range.we_version_compiled < 14) ) {
            log_msg( LOG_ERR, "Interface %s doesn't support scanning", ifname);
            *scan = NULL;
            return -1;
        }

        /* Init timeout value -> 250ms between set and first get */
        tv.tv_sec = 0;
        tv.tv_usec = 250000;

        /* Clean up set args */
        memset(&scanopt, 0, sizeof(scanopt));

        wrq.u.data.pointer = NULL;
        wrq.u.data.flags = 0;
        wrq.u.data.length = 0;

        /* Initiate Scanning */
        if ( iw_set_ext(skfd, ifname, SIOCSIWSCAN, &wrq ) < 0) {
            if( (errno != EPERM) || (scanflags != 0) ) {
                log_msg( LOG_ERR, "Interface %s doesn't support scanning : %s", ifname, strerror(errno) );
                *scan = NULL;
                return -1;
            }
            tv.tv_usec = 0;
        }
        timeout -= tv.tv_usec;

        /* Forever */
        while(1) {
            fd_set rfds; /* File descriptors for select */
            int last_fd; /* Last fd */
            int ret;

            /* Guess what ? We must re-generate rfds each time */
            FD_ZERO(&rfds);
            last_fd = -1;

            /* In here, add the rtnetlink fd in the list */

            /* Wait until something happens */
            ret = select(last_fd + 1, &rfds, NULL, NULL, &tv);

            /* Check if there was an error */
            if(ret < 0) {
                if(errno == EAGAIN || errno == EINTR)
                            continue;
                log_msg( LOG_ERR, "select : %s", strerror(errno) );
                *scan = NULL;
                return -1;
            }

            /* Check if there was a timeout */
            if ( ret == 0 ) {
                unsigned char *	newbuf;

realloc:
                /* (Re)allocate the buffer - realloc(NULL, len) == malloc(len) */
                newbuf = realloc(buffer, buflen);
                if ( newbuf == NULL ) {
                    if ( buffer )
                        free(buffer);
                    fprintf(stderr, "%s: Allocation failed\n", __FUNCTION__);
                    log_msg( LOG_ERR, "Out Of Memory" );
                    *scan = NULL;
                    return -1;
                }
                buffer = newbuf;

                /* Try to read the results */
                wrq.u.data.pointer = buffer;
                wrq.u.data.flags = 0;
                wrq.u.data.length = buflen;
                if ( iw_get_ext(skfd, ifname, SIOCGIWSCAN, &wrq) < 0 ) {
                    /* Check if buffer was too small (WE-17 only) */
                    if ( (errno == E2BIG) && (range.we_version_compiled > 16) ) {
                        /* Some driver may return very large scan results, either
                        * because there are many cells, or because they have many
                        * large elements in cells (like IWEVCUSTOM). Most will
                        * only need the regular sized buffer. We now use a dynamic
                        * allocation of the buffer to satisfy everybody. Of course,
                        * as we don't know in advance the size of the array, we try
                        * various increasing sizes. Jean II */

                       /* Check if the driver gave us any hints. */
                       if ( wrq.u.data.length > buflen )
                           buflen = wrq.u.data.length;
                       else
                           buflen *= 2;

                       /* Try again */
                       goto realloc;
                   }

                   /* Check if results not available yet */
                   if ( errno == EAGAIN ) {
                      /* Restart timer for only 100ms*/
                      tv.tv_sec = 0;
                      tv.tv_usec = 100000;
                      timeout -= tv.tv_usec;
                      if( timeout > 0 )
                          continue;	/* Try again later */
                   }

                   /* Bad error */
                   free(buffer);
                   log_msg( LOG_ERR, "Failed to read scan data : %s", strerror(errno) );
                   *scan = NULL;
                   return -2;
                }
                else
                   /* We have the results, go to process them */
                   break;
            }

            /* In here, check if event and event type
             * if scan event, read results. All errors bad & no reset timeout */
        }

        if( wrq.u.data.length ) {
           struct iw_event iwe;
           struct stream_descr stream;
           int ret;

           iw_init_event_stream(&stream, (char *) buffer, wrq.u.data.length);
           do {
              /* Extract an event and print it */
              ret = iw_extract_event_stream(&stream, &iwe, range.we_version_compiled);
              if( ret > 0 )
                 get_scanning_token(&iwe, &range, scan);
           }
           while (ret > 0);
        }
        else {
            printf("%-8.16s  No scan results\n\n", ifname);
            log_msg( LOG_INFO, "No scan results" );
            *scan = NULL;
        }

        free(buffer);
        return 0;
}

int wifi_free_scan(struct wifi_scan *wifi_list) {
    while (wifi_list != NULL) {
        struct wifi_scan *tmp;
        free(wifi_list->bssid);
        free(wifi_list->ssid);
        tmp = wifi_list;
        wifi_list = wifi_list->next;
        free(tmp);
    }

    return 0;
}
