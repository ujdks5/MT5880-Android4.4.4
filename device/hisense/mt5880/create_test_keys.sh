#!/usr/bin/env bash
# Per-checkout development keys. Do not run this for production signing.
set -euo pipefail
cd "$(dirname "$0")/../../../build/target/product/security"
umask 077
tmp=$(mktemp -d .keys.XXXXXXXX)
trap 'rm -rf "$tmp"' EXIT
for name in testkey platform shared media; do
    if [[ -s "$name.pk8" && -s "$name.x509.pem" ]]; then continue; fi
    if [[ -e "$name.pk8" || -e "$name.x509.pem" ]]; then
        echo "Incomplete existing key pair for $name. Restore it before continuing." >&2
        exit 1
    fi
    openssl req -new -x509 -newkey rsa:2048 -nodes -sha256 -days 3650 \
        -subj "/O=MT5880 Development/CN=$name" \
        -keyout "$tmp/key.pem" -out "$tmp/$name.x509.pem"
    openssl pkcs8 -topk8 -nocrypt -outform DER -in "$tmp/key.pem" -out "$tmp/$name.pk8"
    mv "$tmp/$name.pk8" "$tmp/$name.x509.pem" .
done
