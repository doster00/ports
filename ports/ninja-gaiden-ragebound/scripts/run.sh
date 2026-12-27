#!/bin/bash
# Rodada no RG43H: run.sh <tag> <collect 0|1> <segundos> [inject "35:a 50:a"]; volume 0; ES religado pelo run-test.sh.
# Traz log, rss e dumps de shader (collect) para runs/<tag>/.
set -u
IP=${IP:-IP-DO-CONSOLE}; G=/roms/ports/ninjagaiden; E=/d/Projetos/ports/ninjagaiden
TAG=$1; COL=$2; SECS=$3; INJ=${4:-}; RID=$(( $(date +%s) % 100000000 ))
ssh -n ark@$IP "amixer -q sset Master 0%; cd $G; export BC_CAPTURE_FIRST=\${BC_CAPTURE_FIRST:-1} BC_CAPTURE_EVERY=${CAP_EVERY:-300} T2_MEMORY_FLOOR_MIB=0 ${RUN_ENV:-}; { [ -n \"$INJ\" ] && (sleep 3; sudo -n python3 inject.py \"$INJ\" > reports/inject-$TAG.log 2>&1 &); true; }; timeout $((SECS+90)) bash run-test.sh $TAG $RID $COL $SECS >/dev/null 2>&1; amixer -q sset Master 0%; tail -5 reports/test-$TAG.log"
R=$E/runs/$TAG; mkdir -p $R
scp -q ark@$IP:$G/reports/test-$TAG.log ark@$IP:$G/reports/rss-$TAG.log $R/ 2>/dev/null
scp -q "ark@$IP:$G/data/nvn-zero-shader-*-$RID-*.bin" $R/ 2>/dev/null && echo "dumps: $(ls $R/*.bin | wc -l)"
scp -q "ark@$IP:$G/data/nvn-frame-ppm-$RID-*.bin.gz" $R/ 2>/dev/null && echo "capturas: $(ls $R/*.gz | wc -l)"
echo "run_id=$RID"
