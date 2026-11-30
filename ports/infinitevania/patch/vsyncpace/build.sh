#!/bin/bash
# vsyncpace.so para o ua_host armhf (glibc 2.17+), com zig cc
set -e
cd "$(dirname "$0")"
OUT=${BUILD:-$PWD/out}
mkdir -p "$OUT"
zig cc -target arm-linux-gnueabihf.2.17 -mcpu=cortex_a7 -shared -fPIC -O2 -Wall -o "$OUT/vsyncpace.so" vsyncpace.c
echo "built $OUT/vsyncpace.so"
