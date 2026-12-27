#!/bin/bash
# Sysroot Debian trixie arm64 (o dArkOS é trixie) para compilar com clang --sysroot.
set -e
S=$HOME/work/sysroot-trixie-arm64
rm -rf $S; [ -f $S/usr/lib/aarch64-linux-gnu/libstdc++.so.6 ] && { echo "já existe"; exit 0; }
mmdebstrap --mode=unshare --variant=extract --architectures=arm64 \
  --include=libc6-dev,libstdc++-14-dev,libgcc-14-dev,linux-libc-dev,zlib1g-dev,libdrm-dev,libgbm-dev,libegl-dev,libgles-dev,libgl-dev,libasound2-dev,libudev-dev,libpulse-dev,libdbus-1-dev,libwayland-dev,libxkbcommon-dev,libx11-dev,libxrandr-dev,libxext-dev,libxtst-dev,libxss-dev,libxi-dev,libxcursor-dev,libxfixes-dev,libgtk-3-dev,libx11-xcb-dev,libvulkan-dev,wayland-protocols,libdecor-0-dev,libpipewire-0.3-dev,libevdev-dev,libssl-dev \
  trixie $S.tar http://deb.debian.org/debian
mkdir -p $S && chmod u+w $S; tar --no-same-owner --no-same-permissions --no-overwrite-dir --delay-directory-restore -xf $S.tar -C $S --exclude="./dev/*" && rm $S.tar
# merged-usr: o tar do variant extract não trouxe os links da raiz
for d in lib bin sbin; do [ -e $S/$d ] || ln -s usr/$d $S/$d; done
# links absolutos -> relativos
cd $S && find . -xtype l -lname '/*' | while read l; do t=$(readlink "$l"); ln -sfn "$S$t" "$l"; done
ls $S/usr/lib/gcc/aarch64-linux-gnu
