#!/bin/bash
# Uso: colfilt-batch.sh "modo1 modo2 ..." — roda floresta-perf.sh com AGG_COLFILT=modo (alternar 0/2 por causa do layout variável).
for m in $1; do
  echo "=== AGG_COLFILT=$m $(date +%T)"
  bash /tmp/floresta-perf.sh "AGG_COLFILT=$m"
  grep -E "AGG_COLFILT" /roms/ports/aggelos/reports/run.log | tail -4 | cut -c1-200
  cp /roms/ports/aggelos/reports/run.log /tmp/cf-run-$m-$(date +%H%M%S).log
done
echo "=== FIM $(date +%T)"
