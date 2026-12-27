#!/bin/bash
# PC: run-test.sh <segundos> <tag> "<capturas>" "<injecao>": roda e traz log + capturas em PNG para captures/<tag>
export MSYS_NO_PATHCONV=1; R=/d/Projetos/ports/minishoot/scripts; F=D:/Projetos/ports/foxnforests; cd $R
python r36s.py put $F/scripts/r36s-test.sh /tmp/fox-test.sh; python r36s.py put $R/inject.py /tmp/fox-inject.py 2>/dev/null || python r36s.py put D:/Projetos/ports/minishoot/scripts/inject.py /tmp/fox-inject.py
python r36s.py run "bash /tmp/fox-test.sh $1 $2 '$3' '$4' '$5'; cd /tmp && tar czf fox-$2.tgz fox-$2"
mkdir -p /d/Projetos/ports/foxnforests/captures; python r36s.py get /tmp/fox-$2.tgz $F/captures/$2.tgz
cd /d/Projetos/ports/foxnforests/captures && tar xzf $2.tgz && rm $2.tgz && python -c "
from PIL import Image;import glob
for f in glob.glob('fox-$2/*.ppm'): im=Image.open(f); print(f,im.size); im.save(f[:-3]+'png')"; rm -f fox-$2/*.ppm
cd $R; python r36s.py run "rm -rf /tmp/fox-$2 /tmp/fox-$2.tgz"
