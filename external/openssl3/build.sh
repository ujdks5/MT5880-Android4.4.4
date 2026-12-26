#!/usr/bin/env bash
# Build OpenSSL 3.5 LTS from source for MT5880 (ARMv7-A, VFPv3-D16, no NEON).
# Usage: external/openssl3/build.sh <staging-opt-dir> [jobs]
set -euo pipefail
src=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$src/../.." && pwd)
install_dir=$1
jobs=${2:-20}
out=$root/out/mt5880-port
build=$out/openssl3-build
ndk=${NDK_R25C:-$(if [[ -f "$HOME/Android/Sdk/ndk/25.2.9519653/source.properties" ]]; then echo "$HOME/Android/Sdk/ndk/25.2.9519653"; else echo "$HOME/下载/xbmc-build/ndk/android-ndk-r25c"; fi)}
toolchain=$ndk/toolchains/llvm/prebuilt/linux-x86_64
libgcc=$out/build/target/product/mt5880/obj/MT5880_D16/libgcc.a
crt=$out/build/target/product/mt5880/obj/lib
checker=$root/device/hisense/mt5880/toolchain/check-d16.py

if ! /usr/bin/clang --version | grep -q 'clang version 22\.'; then
    echo 'OpenSSL 3.5 build requires Clang 22' >&2
    exit 1
fi
test -s "$libgcc" || { echo "Missing D16 libgcc: $libgcc (run AOSP build first)" >&2; exit 1; }

cat > "$out/openssl35-cc" <<EOF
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
    begin="$crt/crtbegin_dynamic.o"
    end="$crt/crtend_android.o"
    case " \${args[*]} " in
        *" -shared "*) begin="$crt/crtbegin_so.o"; end="$crt/crtend_so.o" ;;
    esac
    exec /usr/bin/clang --target=armv7a-linux-androideabi19 \\
        --sysroot="$toolchain/sysroot" -B"$toolchain/bin" \\
        -march=armv7-a -mfloat-abi=softfp -mfpu=vfpv3-d16 \\
        -D__ARM_ARCH__=6 -D__ARM_MAX_ARCH__=6 \\
        -fuse-ld=lld -nostdlib "\$begin" "\${args[@]}" "$libgcc" -lc -ldl -lm "\$end"
else
    exec /usr/bin/clang --target=armv7a-linux-androideabi19 \\
        --sysroot="$toolchain/sysroot" -B"$toolchain/bin" \\
        -march=armv7-a -mfloat-abi=softfp -mfpu=vfpv3-d16 \\
        -D__ARM_ARCH__=6 -D__ARM_MAX_ARCH__=6 "\${args[@]}"
fi
EOF
chmod +x "$out/openssl35-cc"

mkdir -p "$build" "$install_dir/lib" "$install_dir/bin" "$install_dir/include" "$install_dir/ssl"
# These macros select OpenSSL's scalar perlasm paths. The compiler still
# targets ARMv7-A, but OpenSSL level 7 also assembles NEON/D32 variants.
# Changes to the wrapper do not appear in OpenSSL's make dependencies.
if [[ -f "$build/Makefile" && "$src/build.sh" -nt "$build/.mt5880-config" ]]; then
    (cd "$build" && make distclean >/dev/null)
fi
if [[ ! -f "$build/Makefile" ]]; then
    # ARMv6 scalar assembly (integer instructions, no NEON/CRC32); every object
    # is checked by check-d16.py below.  Runtime ARMv7/NEON caps are never
    # enabled because no NEON code paths are compiled in.
    (cd "$build" && CC="$out/openssl35-cc" "$src/Configure" linux-armv4 no-tests no-docs \
        '--prefix=/system/opt/openssl3' '--openssldir=/system/opt/openssl3/ssl' >/dev/null)
    touch "$build/.mt5880-config"
fi
# Relink when the driver or platform startup objects change.
for f in libcrypto.so.3 libssl.so.3 apps/openssl; do
    if [[ -f "$build/$f" && ( "$src/build.sh" -nt "$build/$f" || "$crt/crtbegin_dynamic.o" -nt "$build/$f" || "$crt/crtbegin_so.o" -nt "$build/$f" ) ]]; then
        unlink "$build/$f"
    fi
done
# build_libs and build_programs are separate recursive makes that share
# apps/lib object/depfile targets; run them sequentially to avoid .d.tmp races.
(cd "$build" && rm -f libssl.so libcrypto.so && \
    make -j"$jobs" build_libs >/dev/null && make -j"$jobs" build_programs >/dev/null)
for f in libcrypto.so.3 libssl.so.3 apps/openssl; do
    python3 "$checker" "$build/$f"
done

# curl's configure links against $build/lib/libssl.so and libcrypto.so.
mkdir -p "$build/lib"
ln -sf ../libssl.so.3 "$build/lib/libssl.so"
ln -sf ../libcrypto.so.3 "$build/lib/libcrypto.so"

cp -L "$build/libcrypto.so.3" "$build/libssl.so.3" "$install_dir/lib/"
install -m 0755 "$build/apps/openssl" "$install_dir/bin/openssl.bin"
# KitKat's linker does not use DT_RUNPATH. Scope the private libraries to this process.
cat > "$install_dir/bin/openssl" <<'SH'
#!/system/bin/sh
export LD_LIBRARY_PATH=/system/opt/openssl3/lib
exec /system/opt/openssl3/bin/openssl.bin "$@"
SH
chmod 0755 "$install_dir/bin/openssl"
rm -rf "$install_dir/include/openssl"
cp -a "$build/include/openssl" "$install_dir/include/"
cp "$src/apps/openssl.cnf" "$install_dir/ssl/"
# OpenSSL's default trust store points at $openssldir/certs; use Android's
# modern cacerts (PEM <subject-hash>.0 files) for both curl and openssl.
rm -rf "$install_dir/ssl/certs"
ln -s /system/etc/security/cacerts "$install_dir/ssl/certs"
echo "OpenSSL 3.5 built from source -> $install_dir"
