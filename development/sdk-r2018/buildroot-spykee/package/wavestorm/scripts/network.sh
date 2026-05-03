#!/bin/sh
# $Id: network.sh 1891 2008-04-29 16:01:24Z bagland $

hostname=$(cfg get network_hostname)
interface=$(cfg get wifi_if)
network_id=$(cfg get network_id)
mode=$(wpa_cli -i${interface} get_network ${network_id} mode)
last_ssid=$(cfg get wifi_last_ssid)
ssid=$(cfg get wifi_ssid)

cfg set wifi_mode $mode

killall udhcpc 2>/dev/null
killall udhcpd 2>/dev/null

#start from clean slate
/bin/ip addr flush dev $interface

case "$mode" in
	1)
		ip addr add 172.17.6.1/24 brd 172.17.6.255 dev ${interface}
		logger "Starting udhcpd"
		cat <<EOF >/tmp/udhcpd.conf
interface $interface
start 172.17.6.10
end 172.17.6.200
option subnet 255.255.255.0
option lease 86400
lease_file /tmp/udhcpd.leases
max_leases 191
EOF
		udhcpd /tmp/udhcpd.conf
		if [ x"${ssid}" != x"${last_ssid}" ] ; then
		    robot_status PLAY_SOUND 18
		fi
		cfg set wifi_last_ssid ${ssid}
	;;
	0)
		logger "Starting udhcpc"
		serial="$(cfg get serial)"
		hostname="$(cfg get uid)"
		ip="$(cfg get network_ip)"
		interface="$(cfg get wifi_if)"
		
		[ -n "$serial" ] && cid="-c $serial"
		[ -n "$ip" ] && cip="-r $ip"
		[ -n "$hostname" ] && chost="-H $hostname"
		udhcpc $chost $cid $cip -i $interface -t 5 -b 
	;;
	*)
		echo "Unknown mode"
		exit 1
	;;
esac
