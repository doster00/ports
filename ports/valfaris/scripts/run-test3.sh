#!/bin/bash
# PC: run-test3.sh <segundos> <tag> "<capturas>" "<injecao>" "<VAR=val>": como run-test.sh, por ssh direto (IP em R36S_HOST, padrao IP-DO-CONSOLE)
H=ark@${R36S_HOST:-IP-DO-CONSOLE}; F=/d/Projetos/ports/valfaris-r36s
scp -q $F/scripts/r36s-test3.sh $H:/tmp/vf-test.sh && scp -q /d/Projetos/ports/pipistrello/scripts/inject.py $H:/tmp/vf-inject.py
ssh $H "PRE='$PRE' VF_CPU='$VF_CPU' VF_GPU='$VF_GPU' bash /tmp/vf-test.sh $1 $2 '$3' '$4' '$5'; cd /tmp && tar czf vf-$2.tgz vf-$2"
mkdir -p $F/captures && scp -q $H:/tmp/vf-$2.tgz $F/captures/$2.tgz && cd $F/captures && tar xzf $2.tgz && rm $2.tgz
ssh $H "rm -rf /tmp/vf-$2 /tmp/vf-$2.tgz"
