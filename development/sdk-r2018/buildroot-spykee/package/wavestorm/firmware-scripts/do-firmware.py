#!/usr/bin/env python
# $Id: do-firmware.py 1951 2008-05-22 14:13:43Z bagland $

import os, sys, shutil, time

if len(sys.argv) != 2:
    print "Usage: %s [buildroot directory]" % (sys.argv[0])
    
root = sys.argv[1]
rootfs = root + "/rootfs.arm_nofpu.squashfs"
uimage = root + "/uImage"
postupdate = root + "/package/wavestorm/firmware-scripts/post-update.sh"
preupdate = root + "/package/wavestorm/firmware-scripts/pre-update.sh"

if not os.access(rootfs, os.F_OK):
    print rootfs + " is missing\n"
    exit(1)
    
if not os.access(uimage, os.F_OK):
    print uimage + " is missing\n"
    exit(1)

try:
    os.remove("/tmp/firmware/rootfs")
except:
    pass

try:
    os.remove("/tmp/firmware/uImage")
except:
    pass

try:
    os.remove("/tmp/firmware/post-update.sh")
except:
    pass

try:
    os.remove("/tmp/firmware/pre-update.sh")
except:
    pass

try:
    os.rmdir("/tmp/firmware")
except:
    print "Couldn't erase /tmp/firmware"
    exit(1)

os.mkdir("/tmp/firmware")

shutil.copy(rootfs, "/tmp/firmware/rootfs")
shutil.copy(uimage, "/tmp/firmware/uImage")
try:
    shutil.copy(postupdate, "/tmp/firmware")
    shutil.copy(preupdate, "/tmp/firmware")
except:
    pass

localtime = time.localtime()


try:
    version_path = root + "/build_arm_nofpu/root/etc/firmware-version"
    f_version = open(version_path)
    version = f_version.read()
    version = version[0:len(version)-1]
except:
    print "Couldn't get firmware version", version_path, sys.exc_info()[0]
    exit(1)


os.system("tar cf spykee_fw_%s.bin -C /tmp firmware" % version)
