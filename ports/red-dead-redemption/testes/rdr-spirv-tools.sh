#!/bin/bash
set -eu
mkdir -p /home/ark/rdr-spirv
cd /home/ark/rdr-spirv
apt download spirv-tools > download.log 2>&1 || { cat download.log; exit 1; }
for f in spirv-tools*.deb; do dpkg-deb -x "$f" root; done
for f in /home/ark/rdr-shaders/*.spv; do
  root/usr/bin/spirv-dis "$f" -o "$f.txt"
done
head -100 /home/ark/rdr-shaders/shader-1.spv.txt
