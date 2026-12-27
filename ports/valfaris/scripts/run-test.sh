#!/bin/bash
# PC: run-test.sh <segundos> <tag> "<capturas>" "<VAR=val>": roda o Valfaris no R36S (pelo lancador) e traz log, capturas internas e scanout.txt
export MSYS_NO_PATHCONV=1; R=/d/Projetos/ports/minishoot/scripts; F=D:/Projetos/ports/valfaris-r36s; cd $R
python r36s.py put $F/scripts/r36s-test.sh /tmp/vf-test.sh
python r36s.py run "bash /tmp/vf-test.sh $1 $2 '$3' '' '$4'; cd /tmp && tar czf vf-$2.tgz vf-$2"
python r36s.py get /tmp/vf-$2.tgz $F/captures/$2.tgz
cd /d/Projetos/ports/valfaris-r36s/captures && tar xzf $2.tgz && rm $2.tgz
cd $R; python r36s.py run "rm -rf /tmp/vf-$2 /tmp/vf-$2.tgz"
