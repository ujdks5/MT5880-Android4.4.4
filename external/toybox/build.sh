#!/usr/bin/env bash
# Build toybox 0.8.15 from source as /system/bin/toybox for MT5880
# (ARMv7-A, VFPv3-D16, no NEON, Android 4.4.4 / API 19).
# Usage: external/toybox/build.sh <staging-bin-dir> [jobs]
set -euo pipefail
src=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$src/../.." && pwd)
bin_dir=$1
jobs=${2:-20}
out=$root/out/mt5880-port
build=$out/toybox-build
ndk=${NDK_R25C:-$(if [[ -f "$HOME/Android/Sdk/ndk/25.2.9519653/source.properties" ]]; then echo "$HOME/Android/Sdk/ndk/25.2.9519653"; else echo "$HOME/下载/xbmc-build/ndk/android-ndk-r25c"; fi)}
toolchain=$ndk/toolchains/llvm/prebuilt/linux-x86_64
libgcc=$out/build/target/product/mt5880/obj/MT5880_D16/libgcc.a
crt=$out/build/target/product/mt5880/obj/lib
checker=$root/device/hisense/mt5880/toolchain/check-d16.py
cc_wrapper=$out/toybox-cc

test -s "$libgcc" || { echo "Missing D16 libgcc: $libgcc" >&2; exit 1; }

cat > "$cc_wrapper" <<EOF
#!/bin/bash
set -eu
args=()
compile_only=0
has_source=0
for a in "\$@"; do
    case "\$a" in
        -latomic) continue ;;
        -version) args+=("--version"); continue ;;
        -c|-S|-E) compile_only=1 ;;
        *.c|*.cc|*.cpp|*.S|*.o|*.lo|*.a) has_source=1 ;;
    esac
    args+=("\$a")
done
if (( has_source && ! compile_only )); then
    exec /usr/bin/clang --target=armv7a-linux-androideabi19 \\
        --sysroot="$toolchain/sysroot" -B"$toolchain/bin" \\
        -march=armv7-a -mfloat-abi=softfp -mfpu=vfpv3-d16 \\
        -fuse-ld=lld "\${args[@]}" -nostdlib \
        "$crt/crtbegin_dynamic.o" "$libgcc" -lc -ldl -lm "$crt/crtend_android.o"
else
    exec /usr/bin/clang --target=armv7a-linux-androideabi19 \\
        --sysroot="$toolchain/sysroot" -B"$toolchain/bin" \\
        -march=armv7-a -mfloat-abi=softfp -mfpu=vfpv3-d16 "\${args[@]}"
fi
EOF
chmod +x "$cc_wrapper"

mkdir -p "$build" "$bin_dir"
# KitKat bionic shims (API 19 lacks stpcpy/readlinkat/getgr*_r/setmntent/nl_langinfo)
"$cc_wrapper" -Os -fPIC -include "$src/kitkat-compat.h" \
    -I"$src" -c "$src/kitkat-compat.c" -o "$build/kitkat-compat.o"
/usr/bin/llvm-ar rcs "$build/libkitkatcompat.a" "$build/kitkat-compat.o"

export CC="$cc_wrapper"
export STRIP=/usr/bin/llvm-strip
export CFLAGS="-Os -fPIE -include $src/kitkat-compat.h -I$src -I$root/external/libselinux/include"
sys_lib=$out/build/target/product/mt5880/system/lib
applets=$out/build/target/product/mt5880/obj/STATIC_LIBRARIES/libtoybox_kitkat_intermediates/libtoybox_kitkat.a
export LDFLAGS="-pie -L$sys_lib $applets $build/libkitkatcompat.a $sys_lib/libselinux.so $sys_lib/libcutils.so"
# Build out of tree so generated config/headers never pollute the source tree.
rm -rf "$build/src"
cp -a "$src/src" "$build/src"
# Register the API 19 entry points in Toybox's own sorted command table.
# Only the temporary source copy replaces overlapping commands.
cp "$src/config-mt5880" "$build/mt5880.config"
while read -r cmd; do
    name=${cmd^^}
    sed -i "/^# CONFIG_${name} is not set$/d" "$build/mt5880.config"
    echo "CONFIG_$name=y" >> "$build/mt5880.config"
    if [[ $cmd == hd ]]; then unlink "$build/src/toys/other/hd.c"; fi
    cat > "$build/src/toys/android/$cmd.c" <<EOF
/* KitKat platform applet
USE_$name(NEWTOY($cmd, 0, TOYFLAG_BIN|TOYFLAG_NOHELP))

config $name
  bool "$cmd"
  default y
  help
    usage: $cmd [OPTIONS]
*/
#include "toys.h"
extern int kitkat_${cmd}_main(int, char **);
void ${cmd}_main(void)
{
  toys.exitval = kitkat_${cmd}_main(toys.optc+1, toys.argv);
}
EOF
done < "$src/kitkat-applets"
(cd "$build/src" && KCONFIG_ALLCONFIG="$build/mt5880.config" scripts/genconfig.sh -n >/dev/null && \
    make -j"$jobs" toybox >/dev/null)
python3 "$checker" "$build/src/generated/unstripped/toybox"

install -m 0755 "$build/src/toybox" "$bin_dir/toybox"
echo "toybox 0.8.15 built from source -> $bin_dir/toybox"
