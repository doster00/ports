#!/bin/bash
# WSL: ua_host com a correcao de procfix.py, em copia propria (~/gk/pmu-cpu); ~/gk/pmu-armhf fica intacto
set -e
cd ~/gk; [ -d pmu-cpu ] || { mkdir pmu-cpu; cp -a pmu-armhf/runtime pmu-cpu/; }
cp pmu-armhf/runtime/host/{unityhooks,display,glpresent}.c pmu-cpu/runtime/host/
python3 /mnt/d/Projetos/ports/arafell/src/procfix.py pmu-cpu/runtime/host/unityhooks.c
python3 /mnt/d/Projetos/ports/arafell/src/nearest.py pmu-cpu/runtime/host
cd pmu-cpu/runtime/host; bash build.sh 2>&1 | grep -iE "error|warning: unused|implicit" | head; ls -la out/ua_host; sha256sum out/ua_host
cp out/ua_host /mnt/d/Projetos/ports/arafell/build/ua_host.cpu
