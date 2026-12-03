#!/bin/bash
ls -d $HOME/NextOS-Elite-Edition 2>&1 | head -1
find $HOME -maxdepth 3 -type d -iname '*sysroot*' 2>/dev/null
for s in $(find $HOME -maxdepth 3 -type d -iname '*sysroot*' 2>/dev/null); do
  echo "-- $s"; ls $s/lib/aarch64-linux-gnu/libc.so.6 $s/usr/lib/aarch64-linux-gnu/libSDL2-2.0.so* $s/usr/lib/aarch64-linux-gnu/libEGL.so* 2>/dev/null
  ls $s/lib/aarch64-linux-gnu/libc-* $s/usr/lib/aarch64-linux-gnu/libc.so.6 2>/dev/null; strings $s/usr/lib/aarch64-linux-gnu/libc.so.6 2>/dev/null | grep -m1 'GNU C Library'
done
