#!/bin/bash
cd ~/sw/droidplay-core
grep -i -E "scale|resol|handheld|docked|operation.?mode|perf.?mode" docs/env_switches.tsv | cut -c1-260 | head -30
echo ---
grep -rn -o -E "getenv\(\"DM_[A-Z_]*(SCALE|RES|DOCK|HANDHELD|MODE)[A-Z_]*\"\)" dm/host dm/android dm/gfx | sort -u | head -20
