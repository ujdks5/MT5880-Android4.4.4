#!/bin/bash
# Build unmodified mksh R59c against the KitKat API, out of tree.
set -eu
src=$(cd "$(dirname "$0")" && pwd)
ndk=${NDK_R25C:-$(if [[ -f "$HOME/Android/Sdk/ndk/25.2.9519653/source.properties" ]]; then echo "$HOME/Android/Sdk/ndk/25.2.9519653"; else echo "$HOME/下载/xbmc-build/ndk/android-ndk-r25c"; fi)}/toolchains/llvm/prebuilt/linux-x86_64
builtins=$ndk/lib64/clang/14.0.7/lib/linux/libclang_rt.builtins-arm-android.a
test -f "$builtins"
crt=$(cd "$2" && pwd)
# KitKat exports only 32 entries, while the unified NDK headers use NSIG=65.
export HAVE_SYS_SIGNAME=0 HAVE_SYS_SIGLIST=0 HAVE_STRSIGNAL=0
mkdir -p "$1"
cd "$1"
export LC_ALL=C TARGET_OS=Android
export CC="/usr/bin/clang --target=armv7a-linux-androideabi19 --sysroot=$ndk/sysroot -B$ndk/bin -march=armv7-a -mfloat-abi=softfp -mfpu=vfpv3-d16"
export CFLAGS="-Os -mthumb -fPIE -fstack-protector-strong -ffunction-sections -fdata-sections"
export CPPFLAGS="-include $src/android-config.h"
# Clang's native resource directory has no Android runtime. Use r25c's.
export LDFLAGS="-nostdlib $crt/crtbegin_dynamic.o -pie -Wl,--gc-sections,--hash-style=sysv"
export LIBS="$builtins ${builtins%/*}/arm/libunwind.a -ldl -lc $crt/crtend_android.o"
sh "$src/src/Build.sh" -r >configure.log 2>&1 || { tail -60 configure.log >&2; exit 1; }
"$ndk/bin/llvm-strip" --strip-unneeded mksh
