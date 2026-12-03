#!/bin/bash
set -e
W=~/re1-hd-work; mkdir -p $W; cd $W
[ -d RE1-Remake-Recomp ] || git clone --recursive https://github.com/NightSightProductions/RE1-Remake-Recomp.git
cd RE1-Remake-Recomp; git log --oneline -1; git submodule status
[ -d $W/venv ] || python3 -m venv $W/venv
. $W/venv/bin/activate; pip -q install capstone lief 2>&1 | tail -2
python -c "import capstone, lief; print('capstone', capstone.__version__, 'lief', lief.__version__)"
ls; ls framework framework/win32 framework/win32/tools | head -60
