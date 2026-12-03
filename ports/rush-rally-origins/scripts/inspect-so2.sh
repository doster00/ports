#!/bin/bash
p=/home/usuario/rush-rally-origins-work/framework/ports/rushrallyorigins/src
so=/home/usuario/rush-rally-origins-work/gamedata/lib/arm64-v8a/libRushRallyRemastered.so
sed -n '1,30p' $p/imports.gen.c; echo ...; sed -n '380,530p' $p/imports.gen.c
echo "== java"
strings -n 5 $so | grep -E 'brownmonster|^\(.*\)[VZIJFL\[]' | sort -u
