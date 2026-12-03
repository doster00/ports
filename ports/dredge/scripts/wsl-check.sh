#!/bin/bash
cd ~/gk/portmaster-unity || exit 1
git log -1 --format='%h %ci'
git fetch -q origin 2>&1 | tail -2; git log -1 --format='%h %ci' origin/HEAD 2>/dev/null || git log -1 --format='%h %ci' FETCH_HEAD
git status --short | head -5
ls ~/gk/ ; ls ~/gk/target-pmu 2>/dev/null | head
ls runtime/host/out runtime/host/out/arm64 2>/dev/null | head -20
which docker cargo rustc aarch64-linux-gnu-gcc 2>&1
cat setup-rs/tools/pmu.sh 2>/dev/null | head -30
