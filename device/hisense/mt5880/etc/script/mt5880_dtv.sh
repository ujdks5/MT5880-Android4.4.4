#!/sbin/sh
# This service is exclusive to boot-system.img. Only the DTV process sees
# legacy libraries, its IPC endpoints, and the vendor's extra character nodes.
bb=/sbin/busybox
root=/mnt/mt5880-dtv
setprop=/system/bin/setprop
umask 077
exec >/dev/mt5880-dtv.log 2>&1
$bb chmod 0644 /dev/mt5880-dtv.log
[ -f /init.system.rc ] && $bb grep -q '^ro\.mt5880\.trial=1$' /system/build.prop || exit 1
[ -d /sys/module/mtk_mod ] && [ -d /sys/module/mtk_mmap ] || exit 1
ui=0
release_ui() {
    [ "$ui" = 0 ] || return 0
    [ -c /dev/graphics/fb0 ] || return 1
    echo "framework $1"
    "$setprop" sys.mt5880.ready 1 || return 1
    ui=1
}
state() {
    echo "dtv $1"
    "$setprop" sys.mt5880.dtv "$1"
}
fail() {
    echo "$*"
    state failed
    release_ui fallback
    exit 1
}
speaker() {
    "$bb" chroot "$root" /system/bin/mt5880_speaker "$1"
}
diagnose() {
    echo "DTV checkpoint $1"
    [ -f "$root/tmp/dtv_svc_is_ready" ] || echo "missing dtv_svc_is_ready"
    [ -S "$root/tmp/DTVService" ] || echo "missing DTVService socket"
    [ -c /dev/graphics/fb0 ] || echo "missing fb0"
    [ -c /dev/snd/pcmC0D0p ] || echo "missing playback PCM"
    for font in DroidSans.ttf DroidSansFallback.ttf; do
        [ -s "$root/system/fonts/$font" ] || echo "missing font $font"
    done
    # Filter only this launch's wrapper messages so an earlier attempt
    # cannot be mistaken for the current failure.
    /system/bin/logcat -d -v brief 2>/dev/null |
        $bb grep -E "[(] *$pid[)]:" |
        $bb grep -E 'drv_init|TUNERHAL|x_dbg_abort|EEPROM|DTVService|dtv_svc|font' |
        $bb tail -20
}
# The original middleware reads both names *after* initializing the hardware.
# Reject an incomplete tree before touching any driver or starting the service.
check_fonts() {
    for name in DroidSansFallback.ttf DroidSans.ttf; do
        [ -s "$1/system/fonts/$name" ] || fail "missing font $name"
    done
}
state starting
check_fonts ""

# Recreate only the devices used for SoC initialization. Keep block devices,
# the original userdata and the factory CLI out of the process's filesystem.
# This is a trusted root driver service, not a security boundary.
$bb mkdir -m 0700 "$root" || fail "private root exists"
$bb mount -t tmpfs -o mode=0700,nosuid,size=16m tmpfs "$root" || fail "tmpfs"
$bb mkdir -p "$root/system" "$root/tmp" "$root/data" "$root/dev/log" "$root/dev/graphics" || fail "private paths"
$bb mount -o bind /system "$root/system" || fail "system bind"
check_fonts "$root"
bind_file() {
    [ -e "$1" ] || return 1
    : > "$root$1" || return 1
    $bb mount -o bind "$1" "$root$1"
}
bind_file /dev/__properties__ || fail "property area"
for name in null zero random urandom mem ttyMT2 ashmem log/main log/system log/events log/radio graphics/fb0; do
    bind_file "/dev/$name" || echo "unavailable /dev/$name"
done
[ -c "$root/dev/mem" ] || fail "memory device unavailable"
# Same minor numbers as Hisense mknode.sh. Verify majors with the live driver.
vendor_node() {
    major=$($bb awk -v n="$2" '$1=="Block" {exit} $2==n {print $1; exit}' /proc/devices)
    [ "$major" = "$3" ] || fail "unexpected major $2 ($major)"
    $bb mknod -m 0600 "$root/dev/$1" c "$major" "$4" || fail "node $1"
}
vendor_node mtal mtal 241 0
vendor_node cb cb 241 8
vendor_node rmmgr /dev/rmmgr 229 0
vendor_node feeder feeder 247 0
# Use this board's settings without giving the middleware writable EEPROM
# devices. Read in 128-byte blocks as on the original MT5880 firmware.
snapshot() {
    src="$root/dev/.eeprom_$1"
    dst="$root/dev/eeprom_$1"
    vendor_node ".eeprom_$1" "/dev/eeprom_$1" "$2" 0
    $bb chmod 0400 "$src" || fail "EEPROM permissions"
    $bb dd if="$src" bs=128 count="$((($3+127)/128))" | $bb head -c "$3" > "$dst"
    $bb rm "$src" || fail "EEPROM cleanup"
    [ "$($bb stat -c %s "$dst")" = "$3" ] || fail "short EEPROM read $1"
}
snapshot 0 228 2976
snapshot 3 227 4096
snapshot 4 226 192
vendor_node gpio gpio 241 12
vendor_node b2r b2r 243 0
vendor_node jpg jpg 251 0
for spec in fbm_venc:101 fbm_jpg_vdp:111 fbm_png:112 fbm_mpeg:69 fbm_feeder_mmp:79 fbm_scpos_dyn_main:86 fbm_mddi_dyn_main:87; do
    vendor_node "${spec%:*}" fbm 251 "${spec#*:}"
done

# The stock RPC functions are in the ICS libandroid_runtime.so. Keep the
# client root separate from both KitKat /system and the DTV device nodes.
prepare_clients() {
    ics=/mnt/mt5880-ics
    $bb mkdir -m 0700 "$ics" || return 1
    $bb mount -t tmpfs -o mode=0700,nosuid,size=1m tmpfs "$ics" || return 1
    $bb mkdir -p "$ics/system/bin" "$ics/system/lib" "$ics/vendor/lib" "$ics/tmp" "$ics/dev/log" || return 1
    $bb mount -o bind /system/lib/mt5880/ics/lib "$ics/system/lib" || return 1
    # The ICS linker searches /vendor/lib. Expose only the selected KitKat files.
    while IFS= read -r lib; do
        name=${lib##*/}
        [ -f "/system/lib/$lib" ] && [ ! -e "$ics/system/lib/$name" ] || return 1
        if [ "$lib" = mt5880/libdtv_getline.so ]; then
            # The ICS linker reads the little-endian 0x9ec00000 PRE trailer.
            # Keep it on the tmpfs copy only. KitKat uses the ordinary ELF.
            $bb cp "/system/lib/$lib" "$ics/vendor/lib/$name" || return 1
            printf '\000\000\300\236PRE ' >> "$ics/vendor/lib/$name" || return 1
            continue
        fi
        : > "$ics/vendor/lib/$name" || return 1
        $bb mount -o bind "/system/lib/$lib" "$ics/vendor/lib/$name" || return 1
    done < /system/etc/mt5880-ics-shared.txt || return 1
    $bb mount -o bind "$root/tmp" "$ics/tmp" || return 1
    $bb cp /system/lib/mt5880/ics/bin/linker "$ics/system/bin/linker" || return 1
    $bb cp /system/bin/tv-input /system/bin/avcserve "$ics/" || return 1
    $bb chmod 0700 "$ics/system/bin/linker" "$ics/tv-input" "$ics/avcserve" || return 1
    for n in null zero urandom random log/main log/system log/radio __properties__ mtal cb rmmgr feeder; do
        : > "$ics/dev/$n" || return 1
        $bb mount -o bind "$root/dev/$n" "$ics/dev/$n" || return 1
    done
}
clients=0
prepare_clients && clients=1 || echo "ICS clients unavailable"

# Use the stock PTY logging path without the factory crash-on-exit option.
# BusyBox is static. Only the final KitKat-linked process sees the shim.
# Keep stdout in Android's bounded log buffer, never on the flash partitions.
/system/bin/logwrapper -- "$bb" env LD_LIBRARY_PATH=/system/lib/mt5880:/system/lib \
    LD_PRELOAD=libmt5880_dtv_ipc.so "$bb" chroot "$root" /system/bin/dtv_svc -input_fifo </dev/null &
pid=$!
echo "pid $pid"
published=0
waiting_pcm=0
elapsed=0
while kill -0 "$pid" 2>/dev/null; do
    if [ "$published" = 1 ] && {
        [ ! -f "$root/tmp/dtv_svc_is_ready" ] || [ ! -S "$root/tmp/DTVService" ] ||
        [ ! -c /dev/graphics/fb0 ]
    }; then
        state lost || fail "DTV state lost"
        speaker off || echo "speaker mute failed"
        waiting_pcm=0
        published=0
        elapsed=0
        diagnose lost
    fi
    if [ "$published" = 1 ] && [ "$waiting_pcm" = 1 ] && [ -c /dev/snd/pcmC0D0p ]; then
        waiting_pcm=0
        if speaker on; then
            state ready || { speaker off; fail "DTV property"; }
        else
            speaker off || echo "speaker mute failed"
            echo "late PCM present but speaker init failed"
        fi
    fi
    if [ "$published" = 0 ]; then
        if [ -f "$root/tmp/dtv_svc_is_ready" ] && [ -S "$root/tmp/DTVService" ]; then
            if [ -c /dev/graphics/fb0 ]; then
                $bb cat /sys/class/graphics/fb0/virtual_size /sys/class/graphics/fb0/stride /sys/class/graphics/fb0/pan
                [ -c /dev/snd/pcmC0D0p ] || waiting_pcm=1
                if [ "$waiting_pcm" = 0 ] && speaker on; then
                    state ready || { speaker off; fail "DTV property"; }
                else
                    echo "speaker unavailable, PCM disabled"
                    speaker off || echo "speaker mute failed"
                    state noaudio || fail "DTV property"
                fi
                "$setprop" sys.mt5880.panel 1
                if [ "$clients" = 1 ]; then "$setprop" sys.mt5880.clients 1; fi
                release_ui normal || fail "framework trigger"
                published=1
            fi
        fi
        if [ "$elapsed" = 45 ] && [ "$published" = 0 ]; then
            state timeout
            diagnose timeout
            $bb ls -l "$root/tmp" /dev/graphics /dev/snd
        fi
        # If the vendor service is slow, allow Android to use an available
        # framebuffer. Audio remains gated until the real marker and socket.
        if [ "$elapsed" -ge 45 ]; then release_ui fallback; fi
    fi
    if [ "$published" = 1 ]; then
        $bb sleep 3
    else
        $bb sleep 1
        elapsed=$((elapsed+1))
    fi
done
wait "$pid"
echo "dtv_svc exited $?"
state exited
if [ "$published" = 1 ]; then speaker off || echo "speaker mute failed"; fi
diagnose exited
release_ui fallback
exit 1
