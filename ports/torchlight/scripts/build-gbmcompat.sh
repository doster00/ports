#!/bin/bash
# Compila src/compat/tl1gbmcompat.c para aarch64 (shim GBM/EGL do R36S). Uso no WSL: bash scripts/build-gbmcompat.sh
set -e
cd "$(dirname "$0")/.."
mkdir -p build/compat
clang --target=aarch64-linux-gnu --sysroot="$HOME/work/sysroot-trixie-arm64" -fuse-ld=lld \
  -O2 -fPIC -shared -nostartfiles -Wl,-z,lazy -Wl,-soname,tl1gbmcompat.so \
  -o build/compat/tl1gbmcompat.so src/compat/tl1gbmcompat.c
readelf -d --dyn-syms build/compat/tl1gbmcompat.so | grep -E "NEEDED|FUNC" 
sha256sum build/compat/tl1gbmcompat.so
