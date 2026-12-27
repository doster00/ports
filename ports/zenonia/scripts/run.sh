#!/bin/bash
# Rodada no R36S: run.sh <tag> <collect 0|1> <segundos> [inject "35:a 50:a"].
# O teste roda desacoplado do SSH (setsid nohup); run-test.sh põe volume 0, restaura volume/clocks e religa o ES sozinho.
# Traz log, rss, dumps de shader (collect) e capturas para runs/<tag>/.
set -u
IP=${IP:-IP-DO-CONSOLE}; G=/roms/ports/zenonia; E=/d/Projetos/ports/zenonia
TAG=$1; COL=$2; SECS=$3; INJ=${4:-}; RID=$(( $(date +%s) % 100000000 ))
ssh -n ark@$IP "cd $G; export BC_CAPTURE_FIRST=\${BC_CAPTURE_FIRST:-1} BC_CAPTURE_EVERY=${CAP_EVERY:-300} T2_MEMORY_FLOOR_MIB=0 ${RUN_ENV:-}; { [ -n \"$INJ\" ] && (sleep 3; setsid nohup sudo -n python3 inject.py \"$INJ\" > reports/inject-$TAG.log 2>&1 < /dev/null &); true; }; setsid nohup timeout $((SECS+90)) bash run-test.sh $TAG $RID $COL $SECS > /dev/null 2>&1 < /dev/null & echo \$! > reports/pid-$TAG"
sleep $((SECS > 20 ? SECS - 10 : 10))
ssh -n ark@$IP "cd $G; p=\$(cat reports/pid-$TAG); while kill -0 \$p 2>/dev/null; do sleep 3; done; tail -5 reports/test-$TAG.log"
R=$E/runs/$TAG; mkdir -p $R
scp -q ark@$IP:$G/reports/test-$TAG.log ark@$IP:$G/reports/rss-$TAG.log ark@$IP:$G/reports/memprof-$TAG.txt ark@$IP:$G/reports/pmp-$TAG.txt $R/ 2>/dev/null
scp -q "ark@$IP:$G/data/nvn-zero-shader-*-$RID-*.bin" $R/ 2>/dev/null && echo "dumps: $(ls $R/*.bin | wc -l)"
scp -q "ark@$IP:$G/data/nvn-frame-ppm-$RID-*.bin.gz" $R/ 2>/dev/null && echo "capturas: $(ls $R/*.gz | wc -l)"
ssh -n ark@$IP "rm -f $G/data/nvn-frame-ppm-$RID-*.bin.gz"
echo "run_id=$RID"
