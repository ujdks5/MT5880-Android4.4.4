#!/usr/bin/env bash
# Static ramdisk tools must run before /system (and Bionic) are available.
set -euo pipefail
export LC_ALL=C
unset CC CXX AR LD CFLAGS CPPFLAGS LDFLAGS
src=$(cd "$(dirname "$0")" && pwd)
out=$(realpath -m "$1")
ndk=$(realpath "$2")/toolchains/llvm/prebuilt/linux-x86_64
w=$(realpath -m "$3")
# NDK r25c builtins use d16-d18 even with -mfpu=vfpv3-d16 at the call site.
MT5880_BB_LIBGCC=$(realpath -e "$4")
export MT5880_BB_LIBGCC
mkdir -p "$w" "$(dirname "$out")"
cp -a external/busybox external/musl "$w/"
cp "$src/busybox.config" "$w/busybox/.config"
cd "$w"
export CC="/usr/bin/clang --target=armv7a-linux-musleabi -mfloat-abi=softfp -mfpu=vfpv3-d16 -march=armv7-a -std=gnu11 -Wno-unused-command-line-argument"
export AR="$ndk/bin/llvm-ar" RANLIB="$ndk/bin/llvm-ranlib"
sys="$w/root"
(cd musl
    ./configure --target=arm-linux-musleabi --prefix=/usr --disable-shared --disable-wrapper \
        LIBCC="$MT5880_BB_LIBGCC" CFLAGS="-Os -ffunction-sections -fdata-sections"
    make DESTDIR="$sys" install
)
# Copy only Linux UAPI headers after musl installation. The NDK remains read-only.
for h in linux asm-generic mtd; do
    cp -a "$ndk/sysroot/usr/include/$h" "$sys/usr/include/"
done
cp -a "$ndk/sysroot/usr/include/arm-linux-androideabi/asm" "$sys/usr/include/"
export MT5880_BB_SYS="$sys" MT5880_BB_NDK="$ndk"
cd busybox
# Kbuild does not track the archive selected inside the linker wrapper.
if [[ -f .busybox_unstripped.cmd ]]; then unlink .busybox_unstripped.cmd; fi
make ARCH=arm CC="$src/busybox-cc" AR="$AR" LD="$ndk/bin/ld.lld" \
    STRIP="$ndk/bin/llvm-strip" NM="$ndk/bin/llvm-nm" HOSTCC=/usr/bin/gcc busybox
"${MT5880_PYTHON3:-python3}" "$src/toolchain/check-d16.py" busybox_unstripped
install -m 0755 busybox "$out"
