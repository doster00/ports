#!/bin/bash
# Diagnóstico por força seletiva (como no Pipistrello): force.sh <tag> <red|uv|tex|texN|color|alpha> <hashes csv> [s]
# Gera catálogo forçado, roda (sem coleta), restaura o catálogo normal.
set -u
E=/d/Projetos/ports/ninjagaiden; T=$E/src/ng-nx/shader-translator
(cd $T && BC_FORCE_MODE=$2 BC_FORCE_HASHES=$3 python -I gen_catalog.py | tail -1)
CAP_EVERY=${CAP_EVERY:-300} bash $E/scripts/cycle.sh $1 0 ${4:-120}
(cd $T && env -u BC_FORCE_MODE python -I gen_catalog.py | tail -1)
python -I -c "
import glob,collections,sys
for f in sorted(glob.glob('D:/Projetos/ports/ninjagaiden/runs/$1/*.bin'))[-3:]:
    d=open(f,'rb').read();p=d.split(b'\n',3)[3]
    print(f.split('/')[-1], collections.Counter(tuple(p[i:i+3]) for i in range(0,len(p),3*101)).most_common(4))"
