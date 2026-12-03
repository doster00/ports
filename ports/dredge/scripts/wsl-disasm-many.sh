#!/bin/bash
# wsl-disasm-many.sh <lib> <saida> ini:fim ...
L=$1; O=$2; shift 2; : > $O
for r in "$@"; do bash /mnt/d/Projetos/ports/dredge/scripts/wsl-disasm.sh "$L" ${r%%:*} ${r##*:} >> $O; echo "----" >> $O; done
