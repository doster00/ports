#!/bin/bash
# Runs the selftest N times with the same time limit and prints one line per run: how it ended,
# the number of calls and the innermost return addresses. Shows whether a stop is reproducible.
# Usage: tools/repeat.sh <runs> <seconds>
cd "$(dirname "$0")/.." || exit 1
n=${1:-5}; secs=${2:-5}
for i in $(seq "$n"); do
  out=$(SELFTEST_SECS="$secs" ~/dkcr-build/selftest game/disc/DATA/sys/main.dol 80006310 2>&1)
  how=$(printf '%s\n' "$out" | grep -a -o -E 'still running|signal [0-9]+ at host address [^ ]+ \(guest-mapped offset [^)]+\)|indirect call to 0x[0-9a-f]+|untranslated instruction at 0x[0-9a-f]+' | head -1)
  calls=$(printf '%s\n' "$out" | grep -a -o -E '[0-9]+ calls so far' | head -1)
  stack=$(printf '%s\n' "$out" | grep -a 'guest stack' | sed 's/.*first): //' | cut -d' ' -f1-4)
  echo "run $i: ${how:-ended} | ${calls:-?} | ${stack:-no stack}"
done
