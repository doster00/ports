#!/bin/bash
so=/home/usuario/rush-rally-origins-work/gamedata/lib/arm64-v8a/libRushRallyRemastered.so
readelf -lW $so | sed -n '1,40p'
readelf -dW $so | head -40
echo "== tipos de relocação"; readelf -rW $so | awk '/R_AARCH64/{print $3}' | sort | uniq -c
echo "== ABS64 para símbolo indefinido"; readelf -rW $so | awk '$3=="R_AARCH64_ABS64"' | head -20
echo "== indefinidos OBJECT/WEAK"; readelf --dyn-syms -W $so | awk '$7=="UND" && ($4=="OBJECT" || $5=="WEAK")'
grep -rn "pthread_mutex_lock_fake" /home/usuario/rush-rally-origins-work/framework/ | head -3
