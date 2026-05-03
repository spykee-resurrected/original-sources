# If KERNELRELEASE is defined, we've been invoked from the
# kernel build system and can use its language.

#CROSS_COMPILE=/home/bagland/boulot/robot/gumstix-buildroot/build_arm_nofpu/staging_dir/bin/arm-linux-
#ARCH=arm

ifneq ($(KERNELRELEASE),)
     #obj-m := pipo.o moteur.o
#     obj-m := test_gpio.o
      obj-m := ov530.o
# Otherwise we were called directly from the command
# line; invoke the kernel build system.
else
     #KERNELDIR ?= /lib/modules/$(shell uname -r)/build
 #    KERNELDIR ?= /home/bagland/boulot/robot/gumstix-buildroot/build_arm_nofpu/linux-2.6.17gum
     KERNELDIR=/home/bagland/boulot/marvell/kernel/linux-2.6.16.16
     PWD := $(shell pwd)

default:
	$(MAKE) -C $(KERNELDIR) M=$(PWD) modules
endif
