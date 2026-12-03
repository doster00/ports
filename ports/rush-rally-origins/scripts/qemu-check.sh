#!/bin/bash
sr=/home/usuario/nsmbw/sysroot-trixie-arm64
command -v qemu-aarch64 qemu-aarch64-static
for l in $(readelf -dW $sr/usr/lib/aarch64-linux-gnu/libSDL2-2.0.so.0 | awk '/NEEDED/{gsub(/[][]/,"",$NF);print $NF}'); do
  f=$(ls $sr/usr/lib/aarch64-linux-gnu/$l $sr/lib/aarch64-linux-gnu/$l 2>/dev/null | head -1); echo "$l ${f:+ok}"
done
