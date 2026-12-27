#!/bin/bash
# Build the GLES canvas addon in WSL: x64 for tests, ARM64 for the console (glibc 2.28, as pmjs).
set -eu
PORT=$(cd "$(dirname "$0")/.." && pwd)
BASE=$HOME/crosscode
OUT=$BASE/ccgl
NODE_INCLUDE=$BASE/pmjs/.cache/linux-x64/node/include/node
mkdir -p "$OUT/include"
# Only the Khronos headers: system include folders must not leak into the cross build.
for dir in GLES3 KHR; do ln -sfn "/usr/include/$dir" "$OUT/include/$dir"; done
for target in x86_64 aarch64; do
  mkdir -p "$OUT/$target"
  zig cc -target $target-linux-gnu.2.28 -std=c11 -O2 -Wall -Wextra -fPIC -shared -s \
    -I"$NODE_INCLUDE" -I"$OUT/include" "$PORT/src/native/ccgl.c" -ldl -o "$OUT/$target/ccgl.node"
done
mkdir -p "$PORT/build" && cp "$OUT/aarch64/ccgl.node" "$PORT/build/ccgl.node"
sha256sum "$OUT"/*/ccgl.node
