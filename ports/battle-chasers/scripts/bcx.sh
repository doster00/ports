#!/bin/bash
set -e
df -h ~ | tail -1
G=~/bc/game; rm -rf "$G" /tmp/bcx; mkdir -p "$G"
cd "${DOWNLOADS:-/mnt/c/Downloads}/setup_battle_chasers_nightwar_v.24037_(25202)"
innoextract -q -d "$G" setup_*.exe
rm -rf "$G/__redist" "$G/commonappdata" "$G/tmp"
du -sh "$G"
cd ~/gk/portmaster-unity && git pull -q || true; git log -1 --oneline
source ~/gk/venv/bin/activate
PMU=$(command -v pmu || ls ~/gk/portmaster-unity/target/release/pmu)
"$PMU" port check "$G" 2>&1 | tee ~/bc/port-check.txt
