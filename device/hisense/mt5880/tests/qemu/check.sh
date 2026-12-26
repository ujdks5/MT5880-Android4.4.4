#!/usr/bin/env bash
# Local, hardware-free checks. The IPC namespace is discarded after each test.
set -euo pipefail
cd "$(dirname "$0")/../../../../.."
d=device/hisense/mt5880
p=out/mt5880-port/build/target/product/mt5880
r="$p/obj/MT5880_QEMU"
q=${QEMU_ARM:-$(command -v qemu-arm-static)}
ndk="${NDK_R25C:-$(if [[ -f "$HOME/Android/Sdk/ndk/25.2.9519653/source.properties" ]]; then echo "$HOME/Android/Sdk/ndk/25.2.9519653"; else echo "$HOME/下载/xbmc-build/ndk/android-ndk-r25c"; fi)}/toolchains/llvm/prebuilt/linux-x86_64"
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
run_arm() {
    timeout -k 1 15 unshare -Urnpf --mount-proc "$q" -cpu "$cpu" -L "$p" \
        -E ANDROID_PROPERTY_WORKSPACE=8 "$@" 8<"$r/properties"
}
"$d/toolchain/ndk-d16-cc" -O1 -fno-builtin "$d/tests/qemu/memory.c" \
    -L"$p/system/lib" -o "$r/verify-memory"
python3 "$d/toolchain/check-d16.py" "$r/verify-memory"
run_arm "$r/verify-memory"
"$d/toolchain/ndk-d16-cc" -O1 -funwind-tables -fno-builtin-memmove \
    -Iexternal/openssl/include "$d/tests/qemu/d16.c" -L"$p/system/lib" -lcrypto -o "$r/verify-d16"
python3 "$d/toolchain/check-d16.py" "$r/verify-d16"
run_arm "$r/verify-d16"
"$d/toolchain/ndk-d16-cc" -O1 -Iexternal/zlib "$d/tests/qemu/zlib-arm.c" \
    "$p/obj/SHARED_LIBRARIES/libz_intermediates/arch/arm/mt5880.o" \
    -L"$p/system/lib" -lz -o "$r/verify-zlib"
python3 "$d/toolchain/check-d16.py" "$r/verify-zlib"
run_arm "$r/verify-zlib"
python3 - "$r" <<'PYZ'
import pathlib, sys, zlib
r = pathlib.Path(sys.argv[1])
data = (bytes(range(256)) + b'android mt5880'*3)*512
(r/'payload').write_bytes(data)
for strategy in (zlib.Z_DEFAULT_STRATEGY, zlib.Z_HUFFMAN_ONLY, zlib.Z_FIXED):
    c = zlib.compressobj(6, zlib.DEFLATED, 15, 8, strategy)
    (r/('deflate-%d' % strategy)).write_bytes(c.compress(data) + c.flush())
PYZ
for input in "$r"/deflate-*; do
    run_arm "$r/verify-zlib" transcode < "$input" > "$r/recompressed"
    python3 -c 'import sys,zlib; sys.stdout.buffer.write(zlib.decompress(sys.stdin.buffer.read()))' \
        < "$r/recompressed" | cmp - "$r/payload"
done
echo "Host and ARM zlib interoperability PASS"

run_arm "$p/system/bin/toybox" | tr ' ' '\n' > "$r/applets"
while read -r name; do
    test "$(readlink "$p/system/bin/$name")" = toybox
    grep -Fqx "$name" "$r/applets" || { echo "Missing applet $name"; exit 1; }
done < external/toybox/mt5880-applets
test ! -e "$p/system/bin/toolbox"
fallback=$(printf '%0256d' 1)
test "$(run_arm "$p/system/bin/getprop" mt5880.absent "$fallback")" = "$fallback"
test "$(run_arm "$p/system/bin/md5" /dev/null)" = "d41d8cd98f00b204e9800998ecf8427e  /dev/null"
test "$(printf 'b\na\n' | run_arm "$p/system/bin/sort")" = $'a\nb'
echo "Toybox applet registration, links, getprop, md5 and sort PASS"

# Compare the complete digests for several input alignments and block boundaries.
python3 - "$r" <<'PY'
import hashlib, pathlib, sys
r = pathlib.Path(sys.argv[1])
data = bytes(range(256))*17
(r/'digest-input').write_bytes(data)
with (r/'expected').open('wb') as f:
    for n in [0, 1, 55, 56, 63, 64, 111, 112, 127, 128, 129, 255, 256, 4096]:
        for alg in [hashlib.sha1, hashlib.sha256, hashlib.sha384, hashlib.sha512]:
            f.write(alg(data[:n]).digest())
PY
run_arm "$r/verify-d16" digest > "$r/actual"
cmp "$r/expected" "$r/actual"
ossl=(-E LD_LIBRARY_PATH=/system/opt/openssl3/lib -E OPENSSL_CONF=/dev/null)
for alg in sha1 sha256 sha384 sha512 sha3-256; do
    run_arm "${ossl[@]}" "$p/system/opt/openssl3/bin/openssl.bin" dgst "-$alg" -binary \
        < "$r/digest-input" > "$r/actual"
    openssl dgst "-$alg" -binary < "$r/digest-input" | cmp - "$r/actual"
done
# Deterministic public test inputs for OpenSSL 3's ARM stream/block paths.
for cipher in aes-128-ctr chacha20; do
    key=000102030405060708090a0b0c0d0e0f
    if [[ $cipher == chacha20 ]]; then key+=101112131415161718191a1b1c1d1e1f; fi
    options=(enc "-$cipher" -nosalt -K "$key" -iv 000102030405060708090a0b0c0d0e0f)
    run_arm "${ossl[@]}" "$p/system/opt/openssl3/bin/openssl.bin" "${options[@]}" \
        < "$r/digest-input" > "$r/actual"
    openssl "${options[@]}" < "$r/digest-input" | cmp - "$r/actual"
done
run_arm "${ossl[@]}" "$p/system/opt/bin/curl.bin" -V | grep -F 'OpenSSL/3.5.'
echo "OpenSSL digest, AES-CTR and ChaCha20 interoperability PASS"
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
