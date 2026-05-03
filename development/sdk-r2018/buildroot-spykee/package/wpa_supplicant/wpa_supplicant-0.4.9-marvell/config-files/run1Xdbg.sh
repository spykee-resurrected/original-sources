#!/bin/sh
# kill udhcpc and any old supplicant
ps | grep udhcpc | grep wlan | cut -b 1-5 | xargs kill 2>/dev/null
killall wpa_supplicant 2>/dev/null
/bin/wpa_supplicant -Dmarvell -iwlan0 -c$1 -dd
