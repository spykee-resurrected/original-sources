#!/bin/sh
# $Id: robot.sh 1760 2008-02-18 09:18:41Z bagland $

audio_mixer set-samplerate -r 8000

if [ "$(cfg get test_mode)" == 1 ] ; then
	spykee_prod_test -B -u $(cfg get uid)
	exit 0
fi

if [ "$(cfg get robot_)" == "off" ] ; then
    exit 0
fi
 
analog 2>/dev/null 1>/dev/null 
sleep 1
robot -l /dev/null -L /dev/null 2>/dev/null 1>/dev/null

if [ "$(cfg get watchdog_enable)" == "off" ] ; then
    exit 0
fi

sleep 2
cerberus
