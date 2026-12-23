#!/usr/bin/env bash
# Read-only collection from one explicitly named TV. No default USB target.
set -euo pipefail
cd "$(dirname "$0")/../../.."
ip=${1:?Usage: collect.sh TV_IP}
[[ $ip =~ ^[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+$ ]] || exit 2
serial=$ip:5555
adb connect "$serial"
tv=(adb -s "$serial")
[[ $("${tv[@]}" get-state) == device ]] || exit 1
kernel=$("${tv[@]}" shell uname -r | tr -d '\r')
[[ "$kernel" == 3.0.13* ]] || { echo "Unexpected kernel $kernel" >&2; exit 1; }
dir="out/mt5880-port/logs/$(date +%Y%m%d-%H%M%S)-$ip"
umask 077
mkdir -p "$dir"
"${tv[@]}" shell 'id; uname -a; cat /proc/cmdline /proc/modules /proc/mounts; /sbin/busybox ifconfig; cat /dev/mt5880-net.log /dev/mt5880-av.log; if [ -r /dev/mt5880-dtv.log ]; then cat /dev/mt5880-dtv.log; fi; ls -l /dev/graphics /dev/snd; cat /proc/fb /proc/asound/cards /proc/asound/pcm' >"$dir/boot.txt"
if "${tv[@]}" shell 'cat /system/build.prop' | tr -d '\r' | grep -q '^ro\.mt5880\.trial=1$'; then
    "${tv[@]}" shell 'for p in sys.mt5880.stage sys.mt5880.dtv sys.mt5880.ready init.svc.mt5880_dtv sys.boot_completed init.svc.surfaceflinger init.svc.media init.svc.zygote; do echo "$p=$(getprop "$p")"; done'  >"$dir/status.txt"
    "${tv[@]}" shell 'logcat -d -v time' >"$dir/logcat.txt"
    for service in SurfaceFlinger media.audio_flinger media.audio_policy; do
        timeout 15 "${tv[@]}" shell dumpsys "$service" >"$dir/$service.txt" || echo "$service timeout" >&2
    done
fi
echo "$dir"
