#!/usr/bin/env bash
# Build curl 8.24.0 from source against the isolated OpenSSL 3.5 LTS build.
# Usage: external/curl-opt/build.sh <staging-opt-bin-dir> [jobs]
set -euo pipefail
src=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$src/../.." && pwd)
install_dir=$1
jobs=${2:-20}
out=$root/out/mt5880-port
openssl_build=$out/openssl3-build
build=$out/curl8-build
cc_wrapper=$out/openssl35-cc
checker=$root/device/hisense/mt5880/toolchain/check-d16.py

test -f "$openssl_build/lib/libssl.so" || { echo "Build external/openssl3 first" >&2; exit 1; }
test -x "$cc_wrapper" || { echo "Missing CC wrapper: $cc_wrapper" >&2; exit 1; }

mkdir -p "$build" "$install_dir"
if [[ ! -f "$build/Makefile" ]]; then
    (cd "$build" && \
        CC="$cc_wrapper" AR=/usr/bin/llvm-ar RANLIB=/usr/bin/llvm-ranlib \
        CPPFLAGS="-I$root/external/openssl3/include -I$openssl_build/include" \
        "$src/configure" --host=armv7a-linux-androideabi --build=x86_64-pc-linux-gnu \
        --with-openssl="$openssl_build" --with-zlib --without-libpsl \
        --enable-static --disable-shared \
        --disable-ldap --disable-ldaps --disable-rtsp --disable-dict --disable-telnet \
        --disable-tftp --disable-pop3 --disable-imap --disable-smtp --disable-gopher \
        --disable-manual --without-ca-bundle \
        --with-ca-path=/system/etc/security/cacerts \
        --prefix=/system/opt/curl \
        LDFLAGS="-Wl,-rpath,/system/opt/openssl3/lib" >/dev/null)
fi
if [[ -f "$build/src/curl" && ( "$src/build.sh" -nt "$build/src/curl" || "$root/external/openssl3/build.sh" -nt "$build/src/curl" || "$openssl_build/libssl.so.3" -nt "$build/src/curl" ) ]]; then
    unlink "$build/src/curl"
fi
(cd "$build" && make -j"$jobs" -C lib >/dev/null && make -j"$jobs" -C src curl >/dev/null)
python3 "$checker" "$build/src/curl"
install -m 0755 "$build/src/curl" "$install_dir/curl.bin"
cat > "$install_dir/curl" <<'SH'
#!/system/bin/sh
export LD_LIBRARY_PATH=/system/opt/openssl3/lib
exec /system/opt/bin/curl.bin "$@"
SH
chmod 0755 "$install_dir/curl"
echo "curl 8.24 built from source -> $install_dir/curl"
