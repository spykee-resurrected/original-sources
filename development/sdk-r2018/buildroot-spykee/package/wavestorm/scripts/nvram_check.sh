#!/bin/sh
# $Id: nvram_check.sh 1891 2008-04-29 16:01:24Z bagland $

vcd=$(cfg get video-capture-device)
aid=$(cfg get audio-input-device)
aod=$(cfg get audio-output-device)
uid=$(cfg get uid)
modif=0

if [ "$vcd" != "/dev/video0" ] ; then
	modif=1
	cfg set video-capture-device /dev/video0
fi

if [ "$aid" != "/dev/dsp1" ] ; then
	modif=1
	cfg set audio-input-device /dev/dsp1
fi

if [ "$aod" != "/dev/dsp1" ] ; then
	modif=1
	cfg set audio-output-device /dev/dsp
fi

cfg set network_pref 0
cfg set network_id 0

cfg rm wifi_ssid

if [ -z "$uid" ] ; then
    serial=$(mnft_test serial get)
    if [ -z "$serial" ] ; then
	cfg set uid Spykee
    else 
        cfg set uid $serial 
    fi
    modif=1
fi

cfg set wifi_grab 0
cfg rm wifi_last_ssid

if [ "$modif" == "1" ] ; then
	cfg commit
fi



