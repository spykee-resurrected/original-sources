#!/bin/sh
# $Id: cpu_speed.sh 1653 2007-12-20 17:47:41Z bagland $

cpu_speed=$(cfg get cpu_speed)

case "${cpu_speed}" in
	"176")
		logger "Setting cpu speed to 176Mhz"
		set_reg 0x80002030 0xc47	
		;;
	"200")
		logger "Setting cpu speed to 200Mhz"
		set_reg 0x80002030 0xc48
		;;
	"ludicrous speed")
		logger "Setting cpu speed to ludicrous speed"
		set_reg 0x80002030 0xc49
		;;
	*)
		logger "cpu speed not set, putting to 200 Mhz"
		set_reg 0x80002030 0xc48
		;;
esac

