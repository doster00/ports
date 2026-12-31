#!/bin/bash
# WSL: pmu (tag last-armhf) que aceita palavras-chave de shader em UTF-8. Uso: build-pmu.sh host|arm64
set -e
W=~/gk/pmu-arafell
[ -d $W ] || git -C ~/gk/portmaster-unity worktree add --detach $W last-armhf
cd $W; F=setup-rs/crates/shaderx/src/blob.rs
if grep -q 'if !b.is_ascii() {' $F; then
  sed -i '129s/if !b.is_ascii() {/if std::str::from_utf8(b).is_err() {   \/\/ (Ara Fell: a keyword with U+200B at its end)/' $F
fi
python3 /mnt/d/Projetos/ports/arafell/src/pmu-trim-joysticks.py setup-rs/crates/androiddata/src/ggm.rs
git diff setup-rs > /mnt/d/Projetos/ports/arafell/src/pmu-arafell.patch
source ~/.cargo/env 2>/dev/null || true
if [ "$1" = host ]; then cd setup-rs; CARGO_TARGET_DIR=~/gk/target-pmu-arafell cargo build --release -p pmu 2>&1 | tail -4; ls -la ~/gk/target-pmu-arafell/release/pmu
else bash setup-rs/tools/build_pmu.sh ~/gk/pmu-arafell-out 2>&1 | tail -15; ls -la ~/gk/pmu-arafell-out; file ~/gk/pmu-arafell-out/pmu; fi
