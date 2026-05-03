#!/bin/sh
# $Id: wifi.sh 2008 2008-07-25 17:02:37Z bagland $

logger "Wifi script"
msg_leds "wifi_disconnected"

networks=$(cfg get wireless-fav)

killall wpa_supplicant 2>/dev/null
killall wpa_cli 2>/dev/null
rm -f /tmp/wpa_ctrl_* /var/run/wpa_supplicant/*

wifi_conf="/tmp/wifi.conf"
wifi_script="/tmp/wifi-event"
interface=$(cfg get wifi_if)
np=$(cfg get network_pref)

if [ "${wifi_mode}" == "off" ] ; then
	echo "Wifi Disabled"
	exit 1
fi

if [ -z "$np" ] ; then
	np=200
fi

cat <<EOF >${wifi_conf}
ctrl_interface=/var/run/wpa_supplicant
EOF

count=$(($(echo "$networks" | tr ';' '\n' | wc -l)))

if [ -z "$networks" -o "$np" -ge "$count" ] ; then
	uid=$(cfg get uid)
	cat <<EOF >>${wifi_conf}
	  network={
	    ssid="${uid}"
	    key_mgmt=NONE
	    mode=1
	    priority=1
	    frequency=2412
	  }
EOF
else 
	for network in $(echo "$networks" | tr ';' '\n') ; do
	  mode=$(echo "$network" |cut -f 1 -d ':'  )
	  ssid=$(echo "$network" |cut -f 2 -d ':'  )
	  sec=$(echo "$network" |cut -f 4 -d ':'  )
	  key=$(echo "$network" |cut -f 5 -d ':'  )
	  
	  if [ "$np" == "$count" ] ; then
	  	priority=$(($count+200))
	  else
		  priority=$count
	  fi
	  
	  if [ -z "$sec" ] ; then
	      sec="none"
	  fi
	 
	   cat <<EOF >>${wifi_conf}
	network={
	    ssid="$ssid"
EOF
	    
	  case "$mode" in
		adhoc)
			cat <<EOF >>${wifi_conf}
	    key_mgmt=NONE
	    mode=1
EOF
		sec="none"
		;;
		infra)
	        cat <<EOF >>${wifi_conf}
	    mode=0
EOF
		;;
	esac
	
	case "$sec" in
		none)
			cat <<EOF >>${wifi_conf}
	    key_mgmt=NONE
EOF
		;;
		wpa)
			cat <<EOF >>${wifi_conf}
	    psk="${key}"
EOF
		;;
		wep)
			cat <<EOF >>${wifi_conf}
	    key_mgmt=NONE
	    wep_key0=${key}
	    wep_tx_keyidx=0
EOF
		;;
	esac
	
	cat <<EOF >>${wifi_conf}
	    priority=$priority
	  }
EOF
	count=$((count-1))
	done
fi

#wait for wpa_supplicant to terminate
while [ -n "$(ps | grep wpa_supplicant|grep -v grep)" ] ; do
	echo "waiting..."
done

mkdir -p /var/run/wpa_supplicant

#run wpa_supplicant
/sbin/wpa_supplicant -Dmarvell -i${interface} -c${wifi_conf} -B -W 
#probably means that wireless-fav is not correct
if [ x"$?" != x0 ] ; then
    cfg rm wireless-fav
    logger "Removing wifi configuration due to badness: ${networks}"
    robot_log 8 ${networks}
    exec /etc/rc.d/wifi.sh
fi 
/sbin/wpa_cli -i${interface} -a/etc/rc.d/wifi-event.sh -B

