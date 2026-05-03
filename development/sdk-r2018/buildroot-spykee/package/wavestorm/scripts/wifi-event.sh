#!/bin/sh
# $Id: wifi-event.sh 1871 2008-04-21 11:19:54Z bagland $

echo $2 >/tmp/wifi_state

case "$2" in
	"CONNECTED")
		logger "Wifi Connected"
		network_id=$(wpa_cli list_networks|grep CURRENT|cut -f 1)
		cfg set network_id "${network_id}"
		ssid=$(wpa_cli list_networks|grep CURRENT|cut -f 2)
		cfg set wifi_ssid ${ssid}
		robot_log 2 ${ssid}
		/etc/rc.d/network.sh
		killall -HUP mnft_test
		killall -HUP self_test
		msg_leds "wifi_connected"
		cfg set wifi_grab 1
	;;
	"DISCONNECTED")
		msg_leds "wifi_disconnected"
		ssid=$(cfg get wifi_ssid)
		wifi_grab=$(cfg get wifi_grab)
		if [ -n "$ssid" ] ; then  
			robot_log 3 ${ssid}
			cfg set wifi_last_ssid ${ssid}
			cfg rm wifi_ssid
			
		fi
		logger "Wifi Disconnected"
		if [ "${wifi_grab}" == "1" ] ; then
			exit 0
		fi
		killall udhcpd 2>/dev/null
		killall udhcpc 2>/dev/null	
		ip addr flush dev $(cfg get wifi_if)
		cfg rm network_id
	;;
	"AP_NOT_FOUND")
		robot_log 0
		wifi_grab=$(cfg get wifi_grab)
		if [ "${wifi_grab}" == "1" ] ; then
			exit 0
		fi
		logger "not suitable AP found, switching to adhoc"
		cfg set network_pref 200
		/etc/rc.d/wifi.sh &
	;;
	"WPA_PSK_INCORRECT")
		logger "incorrect psk, switching to next network"
		ssid=$(wpa_cli list_networks|grep CURRENT|cut -f 2)
		robot_log 1 ${ssid}
		pref=$(($(cfg get network_pref)+1))
		cfg set network_pref ${pref}
		/etc/rc.d/wifi.sh &
	;;
	*)
		echo "Not launched from wpa_cli"
		exit 1
	;;
esac
