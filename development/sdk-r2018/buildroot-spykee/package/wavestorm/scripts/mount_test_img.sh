#!/bin/sh
# $Id: mount_test_img.sh 1417 2007-09-16 17:07:22Z bagland $

if [ -z "$1" ] ; then
  img="root.ext2"
else
  img="$1"
fi

modprobe vfat
modprobe fat
modprobe ext2
modprobe loop
modprobe nls_cp437
modprobe nls_iso8859-1
modprobe sd_mod
modprobe usb-storage
sleep 6
mount /dev/sda1 /mnt
mkdir /tmp/test_img
mount /mnt/$img /tmp/test_img
mount -t proc none /tmp/test_img/proc
mount -t sysfs none /tmp/test_img/sys

