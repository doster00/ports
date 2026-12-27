#!/bin/bash
# Isolation matrix, one run at a time. usage: wsl-measure.sh <phase: title|map name>
# clean = real cost; calls = counts per Canvas call; native/context = without pixels / without pmjs's JS layer.
set -u
HERE=$(cd "$(dirname "$0")" && pwd); PHASE=$1; TAG=${PHASE//[\/.]/-}
MAP=; [ "$PHASE" = title ] || MAP=$PHASE
for mode in clean calls native context; do
  extra=(); case $mode in calls) extra=(CC_MEASURE_CALLS=1);; native|context) extra=(CC_NULL=$mode);; clean) extra=(CC_SHOTS=3,17);; esac
  bash "$HERE/wsl-run.sh" 90 "$TAG-$mode" CC_MAP="$MAP" CC_EXIT_TITLE=18 "${extra[@]}" >/dev/null
  log=$HOME/crosscode/runs/$TAG-$mode/log.txt
  echo "== $TAG $mode: $(grep -c 'game error' "$log") game errors; $(grep -o 'phase .* reached ms=.*' "$log")"
  grep cc-measure "$log" | tail -1 | sed 's/.*cc-measure\] //'
done
