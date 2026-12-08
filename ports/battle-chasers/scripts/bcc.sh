#!/bin/bash
source ~/gk/venv/bin/activate
PMUNITY_REPO=~/gk/portmaster-unity ~/gk/target-pmu-host/release/pmu port check ~/bc/game 2>&1 | tee ~/bc/port-check.txt
