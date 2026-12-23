#!/sbin/sh
# Supervise WPA and DHCP as a pair. init restarts us after exit.
bb=/sbin/busybox
exec >/dev/mt5880-net.log 2>&1
$bb chmod 0644 /dev/mt5880-net.log
[ -d /sys/module/mt7601Usta ] || $bb insmod /mt7601Usta.ko || exit 1
i=0
while :; do
    for iface in wlan0 ra0; do
        [ -d "/sys/class/net/$iface" ] && break 2
    done
    i=$((i+1))
    [ "$i" -le 30 ] || { echo "MT7601 not enumerated"; exit 1; }
    $bb sleep 1
done
echo "MT7601 $iface"
$bb ifconfig "$iface" up || exit 1
/system/bin/wpa_supplicant -Dwext -i"$iface" -c/mt5880-wpa.conf &
wpa=$!
$bb udhcpc -f -i "$iface" -x hostname:mt5880-tv -s /sbin/mt5880_dhcp.sh -p /dev/mt5880-dhcp.pid -t 5 -T 3 -A 5 &
dhcp=$!
while [ -d "/sys/class/net/$iface" ] && kill -0 "$wpa" && kill -0 "$dhcp"; do
    $bb sleep 3
done
kill "$wpa" "$dhcp" 2>/dev/null
wait
exit 1
