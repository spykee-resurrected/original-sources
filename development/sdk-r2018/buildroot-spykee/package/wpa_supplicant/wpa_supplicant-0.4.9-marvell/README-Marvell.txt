==================================
Procedures to build wpa_supplicant
==================================

   # cd apps/wpa_supplicant-0.4.9
   # make clean; make KERNELDIR=<your_LSP_path> all

   wpa_supplicant will be generated in current directory (./wpa_supplicant).
   Copy wpa_supplicant to target filesystem.

================================
Procedures to run wpa_supplicant
================================
1. Kill mvevent application first.
2. Get running scripts (run1X.sh) under ./config-files.

    or, modify ssid in .conf file and run the following command:  (WPA/PSK TKIP as example)

    # ./wpa_supplicant -Dmarvell -iwlan0 -cwpa_psk_tkip.conf -B

3. Modify ssid which you want to associate with in config file (*.conf)

Launch wpa_supplicant as a daemon:

   # ./run1X.sh wpa_psk_tkip.conf

or debug version,

   # ./run1Xdbg.sh wpa_psk_tkip.conf  

================================
Special note for Autolink
================================

Autolink is built into WLAN kernel driver. 

For WLAN SDK 3.1.1.0, it only works with Marvell built-in supplicant. So if you want to test Autolink, you need to kill external WPA supplicant application and use mvevent instead.

For WLAN SDK 3.1.3.1 or above, it works with external wpa_supplicant.  Use the following configuration for Autolink:

network={
	ssid="Marvell"
	psk="12345678"
	proto=RSN
	key_mgmt=WPA-PSK
	pairwise=CCMP
	group=CCMP
	al_enable=1
	al_sec=5
	al_ontime=20
}


====================================
Power Management for wpa_supplicant
====================================

Go into DPM standby mode with a sleep timer after <N> consecutive scanning times (without finding any suitable AP).  
System wakes up after sleep timer expires and notifies wpa_supplicant to initiates scan.  
If there is no any AP found, increase sleep time by time step.  

These parameters are configurable and can be specified in wpa_supplicant config file as the following: (outside network block, shown default values below)

scan_times=2    /* consecutive scanning times */
min_sleep=5     /* min. sleep time in second */
max_sleep=60    /* max. sleep time in second */
time_step=1     /* incremental step for sleep time in second */

network={
...
}

