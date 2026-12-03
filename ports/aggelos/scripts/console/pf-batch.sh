#!/bin/bash
# Lote de medições da floresta: pf-batch.sh "0 3 7 11" <repetições>; saídas em /tmp/pfb-<v>-<i>.txt
for i in $(seq 1 ${2:-2}); do for v in $1; do
  bash /tmp/floresta-perf.sh "AGG_PREFETCH=$v" > /tmp/pfb-$v-$i.txt 2>&1
done; done
echo fim > /tmp/pfb-done
