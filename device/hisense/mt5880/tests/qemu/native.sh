#!/usr/bin/env bash
# Build with device/hisense/mt5880/build.sh mt5880-native-test first.
# Never bind a listener in the host network namespace.
set -euo pipefail
cd "$(dirname "$0")/../../../../.."
p=out/mt5880-port/build/target/product/mt5880
q=${QEMU_ARM:-$(command -v qemu-arm-static)}
ulimit -c 0
root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT
mkdir -p "$root"/{system/bin,system/lib,dev/log}
cp "$q" "$root/qemu"
cp "$p/system/bin/linker" "$root/system/bin/"
cp "$p/system/lib/"*.so "$root/system/lib/"
cp "$p/obj/MT5880_QEMU/mt5880-native-test" "$root/test"
touch "$root"/dev/log/{main,radio,events,system}
printf '\024\0\0\0\0\0\0\0PROP\253\320\156\374' > "$root/dev/__properties__"
truncate -s 131072 "$root/dev/__properties__"
# KitKat recursive mutexes store a 16-bit owner. Keep emulated TIDs small
# even on hosts where the PID counter has passed 65535.
timeout -k 2 20 unshare -Urnpf --mount-proc bash -eu -c '
    ip link set lo up
    exec chroot "$1" /qemu -cpu cortex-a9,neon=off \
        -E ANDROID_PROPERTY_WORKSPACE=8 /test 8<"$1/dev/__properties__"
' _ "$root"
# Automatic radio routing prefixes the tag. Explicit radio writes leave it intact.
printf '\004use-Rlog/RLOG-RIL\0test\0\004RIL\0test\0' | cmp - "$root/dev/log/radio"
