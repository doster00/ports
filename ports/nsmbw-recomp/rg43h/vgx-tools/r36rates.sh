#!/bin/bash
run() { # $1 = descrição, resto = variáveis
  local d="$1"; shift
  /tmp/vgxrun.sh 75 "$@" >/dev/null 2>&1
  echo "== $d: $(awk '/scene -> 0x005 STAGE/{s=1} s && /rate:/{print $3}' /tmp/vgxrun.log | tail -6 | tr '\n' ' ')"
}
run "padrao" X=0
run "split" GXV_SPLIT=1
echo ark | sudo -S sh -c 'echo 1368000 > /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq' 2>/dev/null
cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq
( sleep 50; cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq > /tmp/f.txt ) &
run "split+1368" GXV_SPLIT=1
echo "freq durante: $(cat /tmp/f.txt)"
echo ark | sudo -S sh -c 'echo 1296000 > /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq' 2>/dev/null
grep -iE "split|fesplit" /tmp/vgxrun.log | head -3
