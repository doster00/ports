#!/bin/bash
# Acrescenta SDL2 (Debian trixie arm64) ao sysroot do nsmbw
set -eu
sr=/home/usuario/nsmbw/sysroot-trixie-arm64
d=/home/usuario/rush-rally-origins-work/debs; mkdir -p $d; cd $d
[ -f Packages ] || curl -fsSL http://deb.debian.org/debian/dists/trixie/main/binary-arm64/Packages.xz | xz -d > Packages
for p in libsdl2-dev libsdl2-2.0-0; do
  f=$(awk -v p=$p '$1=="Package:"{x=($2==p)} x&&$1=="Filename:"{print $2; exit}' Packages)
  echo "$p -> $f"; curl -fsSLO http://deb.debian.org/debian/$f
  dpkg-deb -x $(basename $f) $sr
done
ls $sr/usr/include/SDL2/SDL.h $sr/usr/lib/aarch64-linux-gnu/libSDL2*
