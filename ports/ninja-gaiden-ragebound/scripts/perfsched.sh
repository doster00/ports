#!/bin/bash
# Uma rodada de desempenho na fase 1 (preserva os saves). Uso: perf.sh <tag> ["VAR=x VAR2=y"]
IP=${IP:-IP-DO-CONSOLE}; E=/d/Projetos/ports/ninjagaiden; TAG=$1; G=/roms/ports/ninjagaiden
scp -q $E/scripts/cpusample.sh $E/scripts/waitsample.sh ark@$IP:/tmp/
ssh -n ark@$IP "pgrep -x terminator2d-ne >/dev/null && exit 9; rm -rf $G/saves.perf; cp -r $G/saves $G/saves.perf" || exit 1
ssh -n ark@$IP "sleep 150; p=\$(pgrep -x terminator2d-ne); cat /sys/class/thermal/thermal_zone0/temp /sys/class/devfreq/ff320000.gpu/cur_freq; ls /proc/\$p/task > /tmp/ng-tids.txt; sudo -n perf record -e sched:sched_switch -e sched:sched_wakeup -a -o /tmp/ng-sched.perf -- sleep 3 >/dev/null 2>&1; sudo -n perf script -i /tmp/ng-sched.perf -F comm,tid,cpu,time,event,trace > /tmp/ng-sched.txt 2>/dev/null" > $E/runs/perf-$TAG.txt 2>&1 &
RUN_ENV="BC_DIAG=0 BC_SHADER_DUMP=0 BC_CAPTURE_FIRST=1 ${2:-}" CAP_EVERY=100000 bash $E/scripts/run.sh $TAG 1 230 "60:b 70:b 80:b 90:b 100:b 110:b 125:b 140:b 160:b" >/dev/null 2>&1
wait
ssh -n ark@$IP "rm -rf $G/saves; cp -r $G/saves.perf $G/saves; amixer -q sset Master 30%"
python -I $E/scripts/fps.py $E/runs/$TAG/test-$TAG.log
grep -a "^NVN_PROFILE \|^NVN_PROFILE_DETAIL\|^NVN_PROFILE_REPLAY_CPU" $E/runs/$TAG/test-$TAG.log | tail -3 | cut -c1-200
grep -a "^STOP" $E/runs/$TAG/test-$TAG.log | head -3
cat $E/runs/perf-$TAG.txt
scp -q ark@$IP:/tmp/ng-sched.txt ark@$IP:/tmp/ng-tids.txt $E/runs/$TAG/
