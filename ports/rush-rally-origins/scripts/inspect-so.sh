#!/bin/bash
p=/home/usuario/rush-rally-origins-work/framework/ports/rushrallyorigins/src
so=/home/usuario/rush-rally-origins-work/gamedata/lib/arm64-v8a/libRushRallyRemastered.so
echo "== UNKNOWN imports"; grep -n UNKNOWN $p/imports.gen.c | sed 's/^ *//' | awk '{print $0}' | head -160
echo "== classes/métodos JNI"
strings -n 4 $so | grep -E '^(\(|L?[a-z]+/[a-zA-Z/$]+;?$|com/|brownmonster|android/)' | sort -u | head -120
echo "== nomes de método prováveis"
strings -n 6 $so | grep -E '^(get|set|is|on|call|show|open|request)[A-Z][A-Za-z]+$' | sort -u | head -120
