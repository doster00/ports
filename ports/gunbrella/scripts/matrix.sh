#!/bin/bash
# Matriz de desempenho no R36S (240 s por configuração, espera <= 68 °C entre elas). Saída: experiments/matrix-<data>.txt
cd /d/Projetos/ports/gunbrella
OUT=experiments/matrix-$(date +%Y%m%d-%H%M).txt
IN="40:b 48:b 56:b 64:b 72:b 80:b 88:b 96:b"
run() { # nome clocks gpu cpu env
  for i in $(seq 1 60); do t=$(ssh ark@${CONSOLE_IP} 'cat /sys/class/thermal/thermal_zone0/temp'); [ "$t" -le 68000 ] && break; sleep 20; done
  GB_CLOCKS=$2 GB_GPU_MHZ=$3 GB_CPU_MAX_MHZ=$4 NOBUILD=1 AGG_INPUT="$IN" AGG_SHOTS="110 130 150 170 190 210 230" TAILN=1 bash scripts/deploy-test.sh 240 "CC_TEX_HALF=1 $5" >/dev/null 2>&1
  r=$(ssh ark@${CONSOLE_IP} 'cd /roms/ports/gunbrella; grep XX_FPS reports/run.log | tail -120 | sed "s/.*measured=\([0-9.]*\).*/\1/" | awk "{s+=\$1;n++} END {printf \"fps_med_ult120s=%.1f\", s/n}"; echo; grep -c "^CC_FRAMESKIP skipped" reports/run.log; grep "^CC_FRAMESKIP skipped" reports/run.log | tail -1; grep -c "STOP status" reports/run.log; cat reports/mem.log | sed "s/VmHWM.*VmRSS:/rss/"; grep -E "backoff|restored" reports/clocks.log 2>/dev/null')
  printf "== %s (clocks=%s gpu=%s cpu=%s env=%s) temp0=%s\n%s\n" "$1" "$2" "$3" "$4" "$5" "$t" "$r" >> $OUT
}
run C 1 520 1008 "GB_BLOOM_OFF=1 GB_FOG_LITE=1"
run D 1 520 1008 "GB_BLOOM_OFF=1 GB_FOG_LITE=2"
run E 1 520 1008 "GB_BLOOM_OFF=1 GB_FOG_LITE=1 CC_FRAMESKIP=1"
echo FIM >> $OUT
cat $OUT
