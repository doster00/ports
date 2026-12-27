#!/bin/bash
# PC: run-test.sh <segundos> <tag> "<capturas>" "<injecao>" "<VAR=val>": roda no R36S e traz log + PNG para captures/so-<tag>
export MSYS_NO_PATHCONV=1; R=/d/Projetos/ports/minishoot/scripts; F=D:/Projetos/ports/souldiers; cd $R
python r36s.py put $F/scripts/r36s-test.sh /tmp/so-test.sh; python r36s.py put $F/scripts/inject.py /tmp/so-inject.py; python r36s.py put $F/scripts/drive.py /tmp/so-drive.py
python r36s.py run "MEMDUMP='$MEMDUMP' TESTDATA='$TESTDATA' bash /tmp/so-test.sh $1 $2 '$3' '$4' '$5'; cd /tmp && tar czf so-$2.tgz so-$2"
python r36s.py get /tmp/so-$2.tgz $F/captures/$2.tgz
cd /d/Projetos/ports/souldiers/captures && tar xzf $2.tgz && rm $2.tgz && python ../scripts/sheet.py so-$2 5
cd $R; python r36s.py run "rm -rf /tmp/so-$2 /tmp/so-$2.tgz"
