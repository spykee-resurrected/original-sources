#!/bin/sh
# $Id: post-update.sh 1951 2008-05-22 14:13:43Z bagland $

vcd=$(cfg get video-capture-device)
aid=$(cfg get audio-input-device)
aod=$(cfg get audio-output-device)

if [ "$vcd" != "/dev/video0" ] ; then
	cfg set video-capture-device /dev/video0
fi

if [ "$aid" != "/dev/dsp1" ] ; then
	cfg set audio-input-device /dev/dsp1
fi

if [ "$aod" != "/dev/dsp1" ] ; then
	cfg set audio-output-device /dev/dsp
fi

cfg set nattrav-server "cb1.spykeeworld.com,cb2.spykeeworld.com"

cfg commit

