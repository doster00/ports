#!/bin/bash
cd ~/gk/pmu-main
mkdir -p ~/gk/dredge
APK=/mnt/c/Users/usuario/Downloads/DREDGE-v1.5.18-b100518171-unlocked-apkvision.apk
[ -f ~/gk/dredge/in/dredge.apk ] || { mkdir -p ~/gk/dredge/in; cp "$APK" ~/gk/dredge/in/dredge.apk; }
setup-rs/tools/pmu.sh port check ~/gk/dredge/in/dredge.apk > ~/gk/dredge/check.txt 2> ~/gk/dredge/check.err
echo rc=$?
tail -5 ~/gk/dredge/check.err
cat ~/gk/dredge/check.txt
