#!/bin/bash
set -e
cd ~/gk/portmaster-unity
[ -d ~/gk/pmu-main ] || git worktree add --detach ~/gk/pmu-main origin/main
cd ~/gk/pmu-main
git log -1 --format='%h %ci %s' | cut -c1-150
git submodule update --init --recursive 2>&1 | tail -3
ls
grep -n -i "apk" docs/porting.md | head -30
