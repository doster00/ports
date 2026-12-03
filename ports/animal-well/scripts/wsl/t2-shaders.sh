#!/bin/bash
O=~/sw/nextos-t2; B=$(ls /mnt/c/Users/usuario/AppData/Local/Temp/claude/1c0e685abaf23884/485e4869-c63b-47b3-8480-3ef21c30608d/scratchpad/nextos/t2/terminator2d/.nxruntime/generations/*/files/runtime/bin/terminator2d-nextos)
echo "== funções fora da API NVN (cotm_nvn*), amostra por prefixo"; grep -v -E "^cotm_nvn" $O/funcs.txt | sed -E 's/_.*//' | sort | uniq -c | sort -rn | head -30
echo "== funções de programa/shader"; grep -i -E "program|shader|glsl|bnsh|sass|maxwell|decod|translat|spirv|uniform|cbuf" $O/funcs.txt | grep -v "^cotm_nvn" | head -50
echo "== textos GLSL no binário (início de cada)"; python3 - "$B" <<'PY'
import re,sys
d=open(sys.argv[1],'rb').read()
for m in re.finditer(rb'[\x09\x0a\x0d\x20-\x7e]{40,}',d):
    s=m.group().decode()
    if ('gl_FragColor' in s or 'gl_Position' in s or 'precision ' in s) : print(len(s), repr(s[:160]))
PY
