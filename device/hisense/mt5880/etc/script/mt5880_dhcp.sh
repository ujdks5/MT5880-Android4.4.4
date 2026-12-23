#!/sbin/sh
bb=/sbin/busybox
case "$interface" in wlan0|ra0) ;; *) exit 1 ;; esac
case "$1" in
    deconfig)
        $bb ifconfig "$interface" 0.0.0.0 up
        $bb rm -f /dev/mt5880-ip
        ;;
    bound|renew)
        $bb ifconfig "$interface" "$ip" netmask "${subnet:-255.255.255.0}" up || exit 1
        if [ -n "$router" ]; then
            $bb route del default dev "$interface" 2>/dev/null
            $bb route add default gw "${router%% *}" dev "$interface"
        fi
        echo "$ip" >/dev/mt5880-ip
        $bb chmod 0644 /dev/mt5880-ip
        echo "ADB $ip:5555" >/dev/kmsg
        if [ -x /system/bin/setprop ]; then
            /system/bin/setprop dhcp."$interface".ipaddress "$ip"
            [ -z "$dns" ] || /system/bin/setprop net.dns1 "${dns%% *}"
        fi
        ;;
esac
exit 0
