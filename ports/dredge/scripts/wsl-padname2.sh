#!/bin/bash
cd ~/gk/pmu-main
grep -rn "UA_PAD_NAME" --include=*.md docs runtime | head -8
grep -rn -B2 -A12 "UA_PAD_NAME" runtime/jni/up_input.c | head -50
grep -rn -i "incontrol" docs runtime --include=*.md --include=*.c | head -8
find ~/gk/dredge/port/dredge -maxdepth 2 -name "*.env" -o -maxdepth 2 -name "port.toml" | head; cat ~/gk/dredge/port/dredge/port.toml
