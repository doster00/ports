#!/bin/bash
mkdir -p ~/gk/dredge/libs && cd ~/gk/dredge/libs
[ -f libunity.so ] || unzip -q -j -o ~/gk/dredge/in/dredge.apk 'lib/arm64-v8a/*' -d .
for f in *.so; do
  out=$(aarch64-linux-gnu-readelf -lW $f 2>&1 | awk '$1=="LOAD"{ fl=$7; for(i=8;i<=NF;i++) if($i!~/^0x/) fl=fl$i; printf "  %s off=%s va=%s filesz=%s memsz=%s flg=%s\n",$1,$2,$3,$5,$6,fl}')
  echo "$f"; echo "$out"
done
