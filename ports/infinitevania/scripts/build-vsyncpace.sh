#!/bin/bash
set -e
W=~/gk/vsyncpace-build; rm -rf $W; mkdir -p $W
cp /mnt/d/Projetos/ports/infinitevania/patch/vsyncpace/vsyncpace.c $W/
tr -d '\r' < /mnt/d/Projetos/ports/infinitevania/patch/vsyncpace/build.sh > $W/build.sh
BUILD=$W/out bash $W/build.sh
file $W/out/vsyncpace.so
readelf -d $W/out/vsyncpace.so | grep NEEDED
readelf -V $W/out/vsyncpace.so | grep -oE "GLIBC_[0-9.]+" | sort -u
mkdir -p /mnt/d/Projetos/ports/infinitevania/build
cp $W/out/vsyncpace.so /mnt/d/Projetos/ports/infinitevania/build/
