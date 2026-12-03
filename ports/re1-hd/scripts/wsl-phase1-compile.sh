#!/usr/bin/env bash
# Fase 1 mecânica: não altera o clone; artefatos ficam exclusivamente em ~/re1-hd-work/gog/build-aarch64.
set -uo pipefail

work="$HOME/re1-hd-work"
repo="$work/RE1-Remake-Recomp"
gen="$work/gog/gen"
build="$work/gog/build-aarch64"
report_dir="/mnt/d/Projetos/ports/re1-hd/experiments"
mkdir -p "$build/obj-game" "$build/obj-runtime" "$report_dir"

game_log="$report_dir/phase1-game-aarch64.log"
runtime_log="$report_dir/phase1-runtime-aarch64.log"
summary="$report_dir/phase1-compile-summary.txt"
: > "$game_log"
: > "$runtime_log"
: > "$summary"

cc=(clang --target=aarch64-linux-gnu -O2 -w -I"$repo/framework/win32/runtime" -DRT_RELAX_FP)
start=$(date +%s)
mapfile -t game_sources < <(find "$gen" -maxdepth 1 -type f \( -name 'code_*.c' -o -name 'tables.c' \) -printf '%f\n' | LC_ALL=C sort)
printf 'GAME_SOURCES=%s\n' "${#game_sources[@]}" | tee -a "$game_log"

compile_game() {
  local src obj err
  src="$1"
  obj="$build/obj-game/${src%.c}.o"
  err="$build/obj-game/${src%.c}.err"
  if clang --target=aarch64-linux-gnu -O2 -w -I"$repo/framework/win32/runtime" -DRT_RELAX_FP -c "$gen/$src" -o "$obj" 2>"$err"; then
    printf 'OK %s\n' "$src" >> "$game_log"
    rm -f "$err"
  else
    printf 'ERROR %s\n' "$src" >> "$game_log"
    sed -n '1,12p' "$err" >> "$game_log"
  fi
}
export -f compile_game
export gen build game_log repo
# xargs gives an upper bound of exactly four concurrent compilers.
printf '%s\n' "${game_sources[@]}" | xargs -r -n 1 -P 4 bash -c 'compile_game "$@"' _
mapfile -t game_objs < <(find "$build/obj-game" -maxdepth 1 -name '*.o' -printf '%p\n' | LC_ALL=C sort)
if ((${#game_objs[@]})); then ar rcs "$build/libgame.a" "${game_objs[@]}"; fi
end=$(date +%s)
game_errors=$(grep -c '^ERROR ' "$game_log" || true)
game_ok=$(grep -c '^OK ' "$game_log" || true)
lib_size=$(stat -c '%s' "$build/libgame.a" 2>/dev/null || printf '0')
printf 'GAME ok=%s errors=%s elapsed_s=%s libgame_bytes=%s\n' "$game_ok" "$game_errors" "$((end-start))" "$lib_size" | tee -a "$game_log" "$summary"

printf '\n=== win32.mk ===\n' >> "$runtime_log"
sed -n '1,260p' "$repo/framework/win32/win32.mk" >> "$runtime_log"
printf '\n=== runtime source compile ===\n' >> "$runtime_log"
# Audit every C/C++ implementation source named by the runtime directory and the framework runtime directory.
# Objective-C sources are deliberately excluded by task scope.
mapfile -t rt_sources < <(find "$repo/framework/win32/runtime" "$repo/framework/runtime" -type f \( -name '*.c' -o -name '*.cpp' \) -printf '%p\n' | LC_ALL=C sort)
for src in "${rt_sources[@]}"; do
  rel="${src#$repo/}"
  safe=${rel//\//__}; safe=${safe%.c}; safe=${safe%.cpp}
  obj="$build/obj-runtime/$safe.o"; err="$build/obj-runtime/$safe.err"
  if "${cc[@]}" -I"$repo/framework/runtime" -I"$repo/framework/win32" -c "$src" -o "$obj" 2>"$err"; then
    printf 'OK %s\n' "$rel" >> "$runtime_log"
    rm -f "$err"
  else
    printf 'ERROR %s\n' "$rel" >> "$runtime_log"
    sed -n '1,30p' "$err" >> "$runtime_log"
  fi
done
printf 'RUNTIME ok=%s errors=%s\n' "$(grep -c '^OK ' "$runtime_log" || true)" "$(grep -c '^ERROR ' "$runtime_log" || true)" | tee -a "$runtime_log" "$summary"

printf '\n=== UNSUPPORTED markers in generated C ===\n' >> "$summary"
grep -RniE 'UNSUPPORTED|unsupported instruction|not supported' "$gen" --include='*.c' --include='*.h' >> "$summary" || true
printf '\n=== generator unsupported handling ===\n' >> "$summary"
grep -RniE 'UNSUPPORTED|unsupported instruction|not supported' "$repo/framework/win32/tools/recomp_w32.py" >> "$summary" || true
printf '\n=== functions adjacent to unsupported diagnostics (generation log) ===\n' >> "$summary"
grep -in -C 3 -E 'unsupported|not supported' "$report_dir/gen-gog.log" >> "$summary" || true
