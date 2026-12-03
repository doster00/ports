#!/bin/bash
# Traduz o bhd.exe GOG (sem patches/natives) com o recomp_w32.py do Recomp-Framework 4a99133.
set -e
W=~/re1-hd-work; R=$W/RE1-Remake-Recomp; O=$W/gog
mkdir -p $O; cd $O
. $W/venv/bin/activate
sha256sum ~/re1-hd-gog/bhd.exe
python $R/framework/win32/tools/recomp_w32.py --help 2>&1 | head -30
rm -rf gen; /usr/bin/time -v python -I $R/framework/win32/tools/recomp_w32.py ~/re1-hd-gog/bhd.exe gen 2>&1 | tail -60
ls gen | head; ls gen | wc -l; du -sh gen
