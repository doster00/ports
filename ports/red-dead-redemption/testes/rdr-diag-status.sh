#!/bin/bash
ps -eo pid,etime,comm | grep -E 'rdloader|cc1plus|make|timeout|emulationstatio' || true
for d in /home/ark/rdr-diag-*; do
  echo "$d"
  tail -3 "$d/build.log" 2>/dev/null
  grep 'RD_DIAG' "$d/test.log" 2>/dev/null | tail -8
done
