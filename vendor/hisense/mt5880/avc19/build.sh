#!/usr/bin/env bash
# Keep the legacy lab filenames. Compile with the product's source tree.
set -euo pipefail
umask 077
cd "$(dirname "$0")"
dest=$PWD/bin
mkdir -p "$dest"
cd "${AOSP:-../../../..}"
obj=out/mt5880-port/build/target/product/mt5880/obj
if [[ ${1:-} == --hd ]]; then
    plugin=libstagefrighthw
    name=hd.so
else
    plugin=libmt5880_avc_fast
    name=libstagefrighthw.so
fi
device/hisense/mt5880/build.sh pushavc avcserve avcmedia "$plugin"
install -m 0700 "$obj/lib/$plugin.so" "$dest/$name"
for exe in pushavc avcserve avcmedia; do
    install -m 0700 "$obj/EXECUTABLES/${exe}_intermediates/$exe" "$dest/$exe"
done
