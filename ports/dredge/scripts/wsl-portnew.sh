#!/bin/bash
export PMUNITY_REPO=$HOME/gk/pmu-main
mkdir -p ~/gk/dredge/port && cd ~/gk/dredge/port
[ -d dredge ] || ~/gk/target-pmu-host/release/pmu port new dredge --data ~/gk/dredge/in/dredge.apk --out ~/gk/dredge/port/dredge 2>&1 | tail -25
find dredge -maxdepth 2 | head -40
cat dredge/port.toml
