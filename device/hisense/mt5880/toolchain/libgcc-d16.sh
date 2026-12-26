#!/usr/bin/env bash
# Use GCC 15 arithmetic helpers with a PIC, VFPv3-D16-only ARM unwinder.
set -euo pipefail
src=$(dirname "$0")/gcc15
out=$2
mkdir -p "$(dirname "$out")"
tmp=$(mktemp -d "$out.XXXXXX")
trap 'rm -r "$tmp"' EXIT
cp "$1" "$tmp/libgcc.a"
flags=(-march=armv7-a -mthumb -mfloat-abi=softfp -mfpu=vfpv3-d16 -fPIC -Os
       -Dlinux -D__linux__ -D__ANDROID__ -fno-short-enums)
arm-none-eabi-gcc "${flags[@]}" -c "$src/unwind-arm.c" -o "$tmp/unwind-arm.o"
arm-none-eabi-gcc "${flags[@]}" -c "$src/pr-support.c" -o "$tmp/pr-support.o"
arm-none-eabi-gcc "${flags[@]}" -c "$src/libunwind.S" -o "$tmp/libunwind.o"
"$3" rs "$tmp/libgcc.a" "$tmp/unwind-arm.o" "$tmp/libunwind.o" "$tmp/pr-support.o"
# KitKat libc/libm export the compiler helpers referenced by libgcc_compat.c.
# The bare-metal GCC archive hides them. Use the host LLVM 22 objcopy.
/usr/bin/llvm-objcopy --regex '--set-symbol-visibility=^__.*=default' "$tmp/libgcc.a"
mv "$tmp/libgcc.a" "$out"
