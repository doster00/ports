#!/bin/bash
cd /mnt/d/Projetos/ports/undermine/game/UnderMine/UnderMine_Data
ls -la StreamingAssets | head -30
for f in StreamingAssets/*.bank; do echo "== $f"; xxd -l 96 "$f"; done | head -60
echo "== versões na lib"
grep -aoE '[0-9]+\.[0-9]+\.[0-9]+' Plugins/libfmodstudio.so | sort | uniq -c | sort -rn | head -5
echo "== FMOD.Unity.dll VERSION"
grep -aoE 'fmod[a-zA-Z_]*' Managed/FMOD.Unity.dll | sort -u | head -10
