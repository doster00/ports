#!/bin/bash
cd ~/sw/droidplay-core
find . -name 'shader_split*' ; find . -path ./.git -prune -o -name '*.py' -print | grep -i -E 'shader|spv|unity' | head -20
f=$(find . -name 'shader_split.py' | head -1); [ -n "$f" ] && sed -n 1,80p "$f"
grep -rn "DM_SPV_DIR" --include=*.cpp --include=*.h --include=*.py --include=*.md . | head -10
