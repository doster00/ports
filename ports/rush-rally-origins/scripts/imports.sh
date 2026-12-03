#!/bin/bash
readelf --dyn-syms -W /home/usuario/rush-rally-origins-work/gamedata/lib/arm64-v8a/libRushRallyRemastered.so | awk '$7=="UND" && $8!=""{sub(/@.*/,"",$8); print $8}' | sort -u | tr '\n' ' '
