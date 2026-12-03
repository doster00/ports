#!/bin/bash
cd ~/gk/dredge
PMUNITY_REPO=$HOME/gk/pmu-main ~/gk/target-pmu-host/release/pmu port check ~/gk/dredge/in/dredge.apk > check.txt 2> check.err; echo rc=$?
tail -5 check.err; cat check.txt
