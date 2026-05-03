#!/usr/bin/env python
# $Id: pretty_print_log.py 2007 2008-07-25 17:02:22Z bagland $

import os, sys

log_messages = { "0" : "no suitable ap found, switching to adhoc", \
                 "1" : "key for %(id0)s invalid", # id0: ssid \
                 "2" : "connected to %(id0)s",  # id0: ssid \
                 "3" : "disconnected from %(id0)s",  # id0: ssid \
                 "4" : "user %(id0)s connected", # id0: login \
                 "5" : "user %(id0)s disconnected", # id0: login \
                 "6" : "system boot", \
		 "7" : "wrong wep key or no dhcp on (%id0)s", #id0: ssid \
		 "8" : "bad wifi configuration: (%id0)", #id0: wireless-fav\
               } 

if len(sys.argv) != 2:
    print "Usage: %s log_file" % argv[0]
    exit(0)
    
fp = open(sys.argv[1])

for l in fp.readlines():
    sp = l.split('\t')
    dict = {}
    for i in range(0, len(sp)-2):
        dict["id"+str(i)] = sp[i+2]
    print log_messages[sp[1]] % dict 

    

    




