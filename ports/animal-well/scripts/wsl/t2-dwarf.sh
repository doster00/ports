#!/bin/bash
# Mapa do runtime NextOS (binário publicado do Terminator 2D, com DWARF): arquivos-fonte e funções ligadas a Animal Well / shaders / NVN.
B=$(ls /mnt/c/Users/usuario/AppData/Local/Temp/claude/1c0e685abaf23884/485e4869-c63b-47b3-8480-3ef21c30608d/scratchpad/nextos/t2/terminator2d/.nxruntime/generations/*/files/runtime/bin/terminator2d-nextos)
O=~/sw/nextos-t2; mkdir -p $O
D=$(command -v llvm-dwarfdump-21 || command -v llvm-dwarfdump); N=$(command -v llvm-nm-21 || command -v nm)
$D --debug-info "$B" 2>/dev/null | grep -A2 "DW_TAG_compile_unit" | grep -o 'DW_AT_name\s*("[^"]*")' | sed 's/DW_AT_name\s*("\(.*\)")/\1/' | sort -u > $O/cus.txt
$N -C --defined-only "$B" 2>/dev/null | awk '$2 ~ /[tT]/ {print $3}' | sort -u > $O/funcs.txt
echo "unidades de compilação: $(wc -l < $O/cus.txt), funções: $(wc -l < $O/funcs.txt)"
cat $O/cus.txt | head -80
echo "== funções aw_/animal/nvn/shader (amostra)"
grep -i -E "^aw_|animal|_aw_|shader|bnsh|maxwell|nvn|translat|glsl|decomp" $O/funcs.txt | head -80
