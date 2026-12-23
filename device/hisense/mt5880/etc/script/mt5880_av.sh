#!/sbin/sh
# Driver stage only. The debug ramdisk never starts the vendor middleware.
bb=/sbin/busybox
exec >/dev/mt5880-av.log 2>&1
$bb chmod 0644 /dev/mt5880-av.log
load() {
    name=$1
    shift
    [ -d "/sys/module/$name" ] || $bb insmod "$@" || {
        echo "failed to load $name"
        return 1
    }
}
load mtk_mod /dtv_driver.ko osd1_src_width=960 osd1_src_height=540 osd2_src_width=1920 osd2_src_height=1080 || exit 1
load mtk_mmap /mtk_mmap.ko || exit 1
load ump /ump.ko && load mali /mali_dual.ko
load snd_mtk /snd-mtk.ko

node() {
    [ -r "$1/dev" ] || return 1
    IFS=: read -r major minor < "$1/dev" || return 1
    [ -c "$2" ] || $bb mknod "$2" c "$major" "$minor" || return 1
    $bb chown "${4:-0}:$3" "$2"
    $bb chmod 0660 "$2"
}
$bb mkdir -p /dev/graphics /dev/snd
i=0
while [ "$i" -lt 5 ]; do
    [ -f /sys/class/graphics/fb0/dev ] && [ -f /sys/class/sound/pcmC0D0p/dev ] && break
    $bb sleep 1
    i=$((i+1))
done
node /sys/class/graphics/fb0 /dev/graphics/fb0 1003 || echo "waiting for fb0"
for name in controlC0 pcmC0D0p pcmC0D0c timer; do
    node "/sys/class/sound/$name" "/dev/snd/$name" 1005 || echo "missing $name"
done
$bb ls -l /dev/graphics /dev/snd
if [ -f /init.system.rc ] && $bb grep -q '^ro\.mt5880\.trial=1$' /system/build.prop 2>/dev/null; then
    node /sys/class/ump/ump /dev/ump 2901 1000 || echo "missing UMP"
    node /sys/class/mali/mali /dev/mali 2901 1000 || echo "missing Mali"
    hw=$(/system/bin/getprop ro.hardware)
    case "$hw" in
        mt5880|''|*[!a-zA-Z0-9_.-]*) ;;
        *) $bb ln -s /fstab.mt5880 "/fstab.$hw" ;;
    esac
    /system/bin/setprop sys.mt5880.stage drivers
fi
