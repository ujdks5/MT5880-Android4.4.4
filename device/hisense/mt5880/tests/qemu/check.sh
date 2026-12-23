#!/usr/bin/env bash
# Local, hardware-free checks. The IPC namespace is discarded after each test.
set -euo pipefail
cd "$(dirname "$0")/../../../../.."
d=device/hisense/mt5880
p=out/mt5880-port/build/target/product/mt5880
r="$p/obj/MT5880_QEMU"
q=${QEMU_ARM:-$(command -v qemu-arm-static)}
ndk="${NDK_R25C:-$HOME/Android/Sdk/ndk/25.2.9519653}/toolchains/llvm/prebuilt/linux-x86_64"
cpu=${QEMU_CPU:-cortex-a9,neon=off}
ulimit -c 0
mkdir -p "$r/ics/system" "$r/ics/vendor/lib"
ln -sfn "$PWD/$p/system/lib/mt5880/ics/bin" "$r/ics/system/bin"
ln -sfn "$PWD/$p/system/lib/mt5880/ics/lib" "$r/ics/system/lib"
for link in "$r"/ics/vendor/lib/*.so; do
    if [[ -L "$link" ]]; then unlink "$link"; fi
done
while IFS= read -r lib; do
    test -f "$p/system/lib/$lib"
    if [[ "$lib" == mt5880/libdtv_getline.so ]]; then
        cp "$p/system/lib/$lib" "$r/ics/vendor/lib/libdtv_getline.so"
        printf '\000\000\300\236PRE ' >> "$r/ics/vendor/lib/libdtv_getline.so"
        continue
    fi
    ln -s "$PWD/$p/system/lib/$lib" "$r/ics/vendor/lib/${lib##*/}"
done < "$p/system/etc/mt5880-ics-shared.txt"
# Empty KitKat property workspace with a single root property node.
printf '\024\0\0\0\0\0\0\0PROP\253\320\156\374' > "$r/properties"
truncate -s 131072 "$r/properties"
for name in busyboot_net mt5880_dhcp mt5880_av mt5880_dtv; do
    "$q" -cpu "$cpu" "$p/root/sbin/busybox" sh -n "$d/etc/script/$name.sh"
done

# Send a valid source request. No TV nodes or DTV server are present. Require
# the RPC connection attempt, not just a successful dlsym or a generic exit.
mkdir -p "$r/session"
unshare -Urinpf --mount-proc bash -eu -c '
    root=$1/session
    mount -t tmpfs -o mode=0700,nosuid tmpfs "$root"
    mkdir -p "$root/dev/log" "$root/tmp"
    cp -RL "$1/ics/system" "$1/ics/vendor" "$root/"
    cp "$1/properties" "$root/dev/__properties__"
    cp "$2/system/bin/tv-input" "$root/"
    cp "$3" "$root/qemu"
    printf "\001" > "$root/request"
    rc=0
    timeout -k 1 8 chroot "$root" /qemu -strace -cpu "$4" \
        -E ANDROID_PROPERTY_WORKSPACE=8 -E LD_PRELOAD=libmt5880_ics_compat.so \
        /tv-input session 3<"$root/request" 8<"$root/dev/__properties__" \
        2>"$1/session.log" || rc=$?
    test "$rc" -eq 3
    grep -Eq "connect\\(.*errno=2 " "$1/session.log"
    echo "ICS input reached offline DTV connection PASS"
' _ "$r" "$p" "$q" "$cpu"
/usr/bin/clang --target=armv7a-linux-androideabi19 -mfpu=vfpv3-d16 -mfloat-abi=softfp \
    --sysroot="$ndk/sysroot" --ld-path="$ndk/bin/ld.lld" -nostdlib -fPIE \
    -Wl,-no-pie,--hash-style=sysv -Wl,--dynamic-linker,/system/bin/linker \
    "$p/obj/lib/crtbegin_dynamic.o" "$d/tests/qemu/compat.c" -L"$p/system/lib" -lc -ldl \
    "$p/obj/lib/crtend_android.o" -o "$r/verify-compat"
for prefix in "$r/ics" "$p"; do
    args=()
    if test "$prefix" = "$p"; then
        args=(ipc)
        envargs=(-E LD_LIBRARY_PATH=/system/lib/mt5880:/system/lib)
    else
        envargs=(-E LD_PRELOAD=libmt5880_ics_compat.so)
    fi
    printf '\n%0513d\nend' 0 | timeout -k 1 8 unshare -Urinpf --mount-proc \
        bash -c '"$@"; exit $?' _ "$q" -cpu "$cpu" -L "$prefix" \
        -E ANDROID_PROPERTY_WORKSPACE=8 "${envargs[@]}" \
        "$r/verify-compat" "${args[@]}" 8<"$r/properties"
done
