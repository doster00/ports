#!/bin/bash
# Etapa (a): converte os 3.152 shaders (sm3gles, -P2), valida com glslangValidator e resume. Uso: wsl-gfx-a-run.sh [310|320]
set -u
V=${1:-310}
LOG=/mnt/d/Projetos/ports/re1-hd/experiments/gfx-a.log
exec > >(tee -a $LOG) 2>&1
echo "=== run es $V $(date '+%F %T')"
G=~/re1-hd-work/gfx; OUT=$G/glsl$V; rm -rf $OUT; mkdir -p $OUT
t0=$(date +%s)
ls $G/bin/*.bin | xargs -P2 -n 40 $G/sm3gles -v $V $OUT > $OUT/status.txt 2> $OUT/stderr.txt
# lotes que caíram (processo morto): refaz um a um
for f in $G/bin/*.bin; do b=$(basename $f .bin); grep -q " $b\b\|/$b.bin " $OUT/status.txt || { $G/sm3gles -v $V $OUT $f >> $OUT/status.txt 2>>$OUT/stderr.txt || [ $? -eq 1 ] || echo "CRASH $f rc=$?" >> $OUT/status.txt; }; done
echo "conversão: $(( $(date +%s) - t0 )) s"
t0=$(date +%s)
ls $OUT | grep -E '\.(vert|frag)$' | xargs -P2 -I{} sh -c 'glslangValidator "'$OUT'/{}" > "'$OUT'/{}.val" 2>&1; echo "$? {}"' > $OUT/val.txt
echo "glslang: $(( $(date +%s) - t0 )) s"
cat $OUT/*.row 2>/dev/null | sort > $OUT/sm3_gles_shaders.inc
python3 -I /mnt/d/Projetos/ports/re1-hd/scripts/gfx-a-summary.py $OUT | tee $OUT/summary.txt
