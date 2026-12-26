#!/usr/bin/env bash
# Rebuild locally. No ADB or device access.
set -euo pipefail
cd "$(dirname "$0")/../../.."
port=out/mt5880-port
export OUT_DIR="$port/build"
export TARGET_PRODUCT=aosp_mt5880 TARGET_BUILD_VARIANT=userdebug TARGET_BUILD_TYPE=release
export BUILD_NUMBER=mt5880 LC_ALL=C
export USE_NDK_CLANG="${USE_NDK_CLANG:-1}"
if [[ -z "${NDK_R25C:-}" ]]; then
    for candidate in "$HOME/Android/Sdk/ndk/25.2.9519653" "$HOME/下载/xbmc-build/ndk/android-ndk-r25c"; do
        if [[ -f "$candidate/source.properties" ]]; then
            NDK_R25C="$candidate"
            break
        fi
    done
fi
export NDK_R25C="${NDK_R25C:-$HOME/下载/xbmc-build/ndk/android-ndk-r25c}"
if [[ "$USE_NDK_CLANG" == 1 || "$USE_NDK_CLANG" == true ]]; then
    grep -q 'Pkg.Revision = 25.2.9519653' "$NDK_R25C/source.properties"
    /usr/bin/clang --version | grep 'clang version 22.1.8 '
    arm-none-eabi-gcc -dumpfullversion | grep '^15\.'
    arm-none-eabi-g++ -dumpfullversion | grep '^15\.'
    # Clang uses GAS for legacy assembly.
    arm_as="$PWD/device/hisense/mt5880/toolchain/arm-as"
    "$arm_as/as" --version | head -1
fi
mkdir -p "$OUT_DIR"
chmod 700 "$port"
if [[ ! -e "$OUT_DIR/host" ]]; then
    mkdir -p out/host
    ln -s ../../host "$OUT_DIR/host"
fi
if [[ -n "${MT5880_TARGET_DIR:-}" && ! -e "$OUT_DIR/target" ]]; then
    mkdir -p "$MT5880_TARGET_DIR"
    ln -s "$(realpath "$MT5880_TARGET_DIR")" "$OUT_DIR/target"
fi
export JAVA_HOME="${MT5880_JDK:-${JAVA_HOME:-}}"
export ANDROID_JAVA_HOME="$JAVA_HOME"
if [[ -z "$JAVA_HOME" ]] || ! "$JAVA_HOME/bin/javac" -version 2>&1 | grep -q '^javac 1\.7\.'; then
    echo "Set MT5880_JDK to an unpacked JDK 7." >&2
    exit 1
fi
py3=$(command -v python3)
export MT5880_PYTHON3="$py3"
export PATH="$JAVA_HOME/bin:${MT5880_PY2_BIN:-/usr/bin}:$PATH"
export PYTHONDONTWRITEBYTECODE=1
python -c 'import sys, zipfile, zlib; assert sys.version_info[:2] == (2, 7)' || {
    echo "Set MT5880_PY2_BIN to a directory containing python 2.7 as python." >&2
    exit 1
}
for name in testkey platform shared media; do
    for ext in pk8 x509.pem; do
        test -s "build/target/product/security/$name.$ext" || {
            echo "Run device/hisense/mt5880/create_test_keys.sh first." >&2
            exit 1
        }
    done
done
test -s "${MT5880_ADB_PUB:-$HOME/.android/adbkey.pub}" || {
    echo "Set MT5880_ADB_PUB to your local ADB public key." >&2
    exit 1
}
test -s "${MT5880_WIFI_CONF:-$HOME/.config/mt5880/wpa.conf}" || {
    echo "Run python3 device/hisense/mt5880/wifi_config.py first" >&2
    exit 1
}
# Migrate existing product outputs from the software-only EGL configuration.
system_out="$OUT_DIR/target/product/mt5880/system"
# make_ext4fs packs the entire staging tree, including retired PRODUCT_COPY_FILES.
ics_src=vendor/hisense/mt5880/stock/ics/system/lib
for lib in "$system_out"/lib/mt5880/ics/lib/*.so; do
    [[ -f "$lib" && ${lib##*/} != libmt5880_ics_compat.so ]] || continue
    [[ -f "$ics_src/${lib##*/}" ]] || unlink "$lib"
done
alias_path="$system_out/lib/egl/libGLES.so"
if [[ -L "$alias_path" && $(readlink "$alias_path") == libGLES_android.so ]]; then
    unlink "$alias_path"
fi
old_xml="$system_out/etc/sepolicy/desktop-ump.xml"
if cmp -s "$old_xml" vendor/hisense/mt5880/desktop-ump.xml; then
    unlink "$old_xml"
fi
# The prebuilt host gcc-sdk is absent from this tree and the system gcc
# lacks 32-bit multilib, so build host tools with the system 64-bit gcc.
# System gcc 15 is stricter than the original gcc 4.6: demote legacy C++
# conversion errors in host tools to warnings via -fpermissive.
# Minimal external/compiler-rt provides libcompiler_rt-extras (__mulodi4).
# ART 4.4 host code assumes a 32-bit host; this TV uses Dalvik, so skip host ART.
# Optional module goals provide a compile check without packaging images.
goals=("$@")
if (( ! $# )); then goals=(bootimage mt5880-trial systemimage); fi
# This reduced tree uses the host e2fsprogs for image checks.
host_e2fsck=$(command -v e2fsck) || { echo "Install e2fsprogs and add it to PATH." >&2; exit 1; }
make_env=(
    E2FSCK="$host_e2fsck"
    HOST_TOOLCHAIN_PREFIX=/usr/bin
    BUILD_HOST_64bit=1
    HOST_GLOBAL_CPPFLAGS=-fpermissive
    WITH_HOST_DALVIK=false
    WITHOUT_CHECK_API=true
)
# Isolated TLS 1.3 stack (OpenSSL 3.5 LTS + curl 8.24.0) is built from source
# into /system/opt/openssl3 and /system/opt/bin, keeping system OpenSSL 1.0.1e
# untouched for vendor closed-source binaries.
if (( ! $# )); then
    # Build the D16 runtime and CRT objects before source-only components
    # (OpenSSL/curl) link against them.
    make -j"${JOBS:-20}" "${make_env[@]}" \
        "$OUT_DIR/target/product/mt5880/obj/MT5880_D16/libgcc.a" \
        "$OUT_DIR/target/product/mt5880/obj/lib/crtbegin_dynamic.o" \
        "$OUT_DIR/target/product/mt5880/obj/lib/crtend_android.o" \
        "$OUT_DIR/target/product/mt5880/obj/lib/crtbegin_so.o" \
        "$OUT_DIR/target/product/mt5880/obj/lib/crtend_so.o"
    # make_ext4fs includes retired executables left by earlier products.
    for old in bin/toolbox bin/toolbox-legacy opt/bin/toolbox-legacy; do
        if [[ -e "$system_out/$old" || -L "$system_out/$old" ]]; then
            unlink "$system_out/$old"
        fi
    done
    # Retire the generated shim from older staging directories.
    if cmp -s "$system_out/bin/toolbox-compat" "$port/toybox-build/toolbox-compat"; then
        unlink "$system_out/bin/toolbox-compat"
    fi
    "$PWD/external/openssl3/build.sh" \
        "$OUT_DIR/target/product/mt5880/system/opt/openssl3" "${JOBS:-20}"
    "$PWD/external/curl-opt/build.sh" \
        "$OUT_DIR/target/product/mt5880/system/opt/bin" "${JOBS:-20}"
fi
make -j"${JOBS:-20}" "${make_env[@]}" "${goals[@]}"
if (( $# )); then exit 0; fi
"$py3" device/hisense/mt5880/package.py "$OUT_DIR/target/product/mt5880" "$port/images"
# Keep the conventional product image names in sync with the validated output.
product=out/target/product/mt5880
mkdir -p "$product"
for name in boot.img boot-system.img system.img; do
    install -m 0600 "$port/images/$name" "$product/$name"
done
install -m 0600 "$OUT_DIR/target/product/mt5880/ramdisk.img" "$product/ramdisk.img"
install -m 0644 "$OUT_DIR/target/product/mt5880/kernel" "$product/kernel"
mkdir -p "$product/root"
cp -a "$OUT_DIR/target/product/mt5880/root/." "$product/root/"
