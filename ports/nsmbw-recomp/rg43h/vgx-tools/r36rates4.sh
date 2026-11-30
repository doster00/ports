#!/bin/bash
md5sum /roms/ports/nsmbw/WiiCompiled.vgx "/roms/ports/New Super Mario Bros. Wii.sh" | cut -c1-12
run() { local d="$1"; shift; /tmp/vgxrun.sh 100 "$@" >/dev/null 2>&1
  local r; r=$(awk '/scene -> 0x005 STAGE/{s=1;n=0} s && /rate:/{n++; if(n>1){t+=$3;c++; v=v" "$3}} END{printf "media %.1f (%d amostras):%s", t/c, c, v}' /tmp/vgxrun.log)
  echo "== $d: $r"; }
run "padrao" X=0
run "sem reverb" NSMBW_NO_REVERB=1
echo ark | sudo -S sh -c 'echo 1368000 > /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq' 2>/dev/null
run "sem reverb + 1368" NSMBW_NO_REVERB=1
echo ark | sudo -S sh -c 'echo 1296000 > /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq' 2>/dev/null
grep -c "" /tmp/vgxrun.log >/dev/null
