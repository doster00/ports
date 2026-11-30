#!/bin/bash
set -eu
python3 /mnt/d/Projetos/ports/nsmbw-recomp/rg43h/vgx-tools/diag16-fix-copyrun.py
bash /mnt/d/Projetos/ports/nsmbw-recomp/rg43h/vgx-tools/diag16-compile.sh
cp ~/nsmbw/build-a64-pgouse-fpg/WiiCompiled /mnt/d/Projetos/ports/nsmbw-recomp/rg43h/vgx-tools/out/diag16/WiiCompiled.copy2
