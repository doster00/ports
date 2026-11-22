#!/bin/bash
echo '=== CPU ==='
cat /sys/devices/system/cpu/online
for p in /sys/devices/system/cpu/cpufreq/policy*; do
  echo "$p"
  for f in scaling_governor scaling_min_freq scaling_max_freq cpuinfo_max_freq scaling_cur_freq; do printf '%s=' "$f"; cat "$p/$f"; done
done
echo '=== TEMPERATURE ==='
for t in /sys/class/thermal/thermal_zone*; do printf '%s ' "$(cat "$t/type")"; cat "$t/temp"; done
echo '=== AFFINITY ==='
ps -eLo pid,tid,psr,pcpu,comm | grep -E 'gow|ApeWorker|Sce|audio_out|Bink' | head -35
for pid in $(pgrep -x gow-g52-experim); do
  echo "PID=$pid"
  grep -E 'Cpus_allowed_list|Threads' /proc/$pid/status
done
echo '=== RUNTIME LIMITS ==='
grep -E 'PROFILE-SELECT|guest-cores|AUDIO-CORES|RESOLUTION|PACING.*mode|PROFILE-SKIP|PROFILE-LATENCY' /roms/ports/gow-collection-vita/.runs/rg52/log.txt | tail -14
echo '=== LAUNCHER LIMITS ==='
grep -nEi 'cpumax|cpufreq|taskset|cores|governor|timeout' /roms/ports/gow-collection-vita/runtime/run-rg52.sh
