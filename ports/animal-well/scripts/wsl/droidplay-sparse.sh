#!/bin/bash
set -e
cd ~/sw/droidplay-core
git sparse-checkout init --no-cone
cat > .git/info/sparse-checkout <<'L'
/*
!/*/
/dm/*
!/dm/*/
/dm/android/
/dm/host/
/dm/games/010020D01AD24000/
/dm/games/README.md
/dm/games/*.tsv
/docs/*.md
/docs/*.tsv
/docs/reference/
/scripts/
L
time git checkout -q f9c4792d9a86ba67381562739c069f40d037943f
du -sh dm/android dm/host docs dm/games 2>/dev/null
wc -l dm/android/*.c dm/android/*.inc | sort -n | tail -15
wc -l dm/host/* 2>/dev/null | sort -n | tail -25
