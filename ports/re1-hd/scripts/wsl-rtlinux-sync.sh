#!/usr/bin/env bash
# Copia apenas os 23 fontes Apple da referência imutável (framework 4a99133).
set -euo pipefail

repo="$HOME/re1-hd-work/RE1-Remake-Recomp"
dst="/mnt/d/Projetos/ports/re1-hd/src/runtime-linux"
test "$(git -C "$repo/framework" rev-parse HEAD)" = "4a9913370ee89e7d5a302ad69e4078c7ac660c56"
mkdir -p "$dst/runtime" "$dst/win32-runtime"

for f in bcrypt boot dinput display files handles kernel32 pdh rt sockets steam system user32 wasapi window xaudio2; do
  cp "$repo/framework/runtime/$f.c" "$dst/runtime/$f.c"
done
for f in kernel32 misc rt32 xaudio2_9; do
  cp "$repo/framework/win32/runtime/$f.c" "$dst/win32-runtime/$f.c"
done

printf 'Fonte: Recomp-Framework 4a99133; cópia criada em %s\n' "$(date -u +%FT%TZ)" > "$dst/REFERENCE.txt"
