#!/usr/bin/env bash
# Compila a cópia Linux do runtime; não altera o clone de referência.
set -uo pipefail

repo="$HOME/re1-hd-work/RE1-Remake-Recomp"
src="/mnt/d/Projetos/ports/re1-hd/src/runtime-linux"
out="$HOME/re1-hd-work/gog/build-aarch64/runtime-linux"
report="/mnt/d/Projetos/ports/re1-hd/experiments/runtime-linux-aarch64.log"
mkdir -p "$out"; : > "$report"
compile() {
  local f="$1" rel obj err
  rel="${f#$src/}"; obj="$out/${rel//\//__}.o"; err="$obj.err"
  if clang --target=aarch64-linux-gnu -O2 -w -DRT_RELAX_FP -I"$src" -I"$repo/framework/runtime" -I"$repo/framework/win32/runtime" -I"$repo/framework/win32" -c "$f" -o "$obj" 2>"$err"; then printf 'OK %s\n' "$rel" >> "$report"; rm -f "$err"; else printf 'ERROR %s\n' "$rel" >> "$report"; sed -n '1,40p' "$err" >> "$report"; fi
}
export repo src out report
find "$src/runtime" "$src/win32-runtime" -name '*.c' -print0 | xargs -0 -r -n1 -P2 bash -c '
  f="$1"; rel="${f#$src/}"; obj="$out/${rel//\//__}.o"; err="$obj.err"
  if clang --target=aarch64-linux-gnu -O2 -w -DRT_RELAX_FP -include "$src/plat_linux.h" -I"$src" -I"$repo/framework/runtime" -I"$repo/framework/win32/runtime" -I"$repo/framework/win32" -c "$f" -o "$obj" 2>"$err"; then printf "OK %s\\n" "$rel" >> "$report"; rm -f "$err"; else printf "ERROR %s\\n" "$rel" >> "$report"; sed -n "1,40p" "$err" >> "$report"; fi
' _
printf 'RESULT ok=%s errors=%s\n' "$(grep -c '^OK ' "$report" || true)" "$(grep -c '^ERROR ' "$report" || true)" | tee -a "$report"
