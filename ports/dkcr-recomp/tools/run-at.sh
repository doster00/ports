#!/bin/bash
# Runs the selftest from the entry point for each number of seconds given, and prints the summary
# lines of each stop (calls so far, guest stack, any error). Usage: tools/run-at.sh 5 20
cd "$(dirname "$0")/.." || exit 1
for s in "$@"; do
  echo "== ${s} s"
  SELFTEST_SECS="$s" ~/dkcr-build/selftest game/disc/DATA/sys/main.dol 80006310 2>&1 |
    grep -a -E 'calls so far|guest stack|still running|indirect call|untranslated|signal|scheduler idle|loop budget' | cut -c1-300
done
