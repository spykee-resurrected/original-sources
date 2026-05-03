#!/bin/sh
# $Id: upgrade.sh 1881 2008-04-24 11:43:25Z bagland $

logger "starting firmware upgrade"

cd /tmp
tar xf /tmp/firmware.bin
if [ $? != 0 ] ; then
    logger "firmware upgrade failed"
    exit 1
fi
if [ -x /tmp/firmware/pre-update.sh ] ; then
    /tmp/firmware/pre-update.sh
    if [ $? != 0 ] ; then
        logger "pre-upgrade.sh failed"
        exit 1
	fi
fi

if [ -f /tmp/firmware/uImage ] ; then
	flashcp /tmp/firmware/uImage /dev/mtd0
fi

if [ -f /tmp/firmware/rootfs ] ; then
	flashcp /tmp/firmware/rootfs /dev/mtd1
fi

if [ -x /tmp/firmware/post-update.sh ] ; then
    /tmp/firmware/post-update.sh
    if [ $? != 0 ] ; then
        logger "post-upgrade.sh failed"
        exit 1
	fi
fi

logger "firmware upgrade ok, rebooting"

reboot
