#!/bin/bash
# pmu da tag last-armhf aceitando versoes Unity 5.x (rx.rs exigia 4 digitos no ano). Worktree proprio.
set -e
W=$HOME/gk/pmu-fox
[ -d $W ] || git -C $HOME/gk/pmu-armhf worktree add --detach $W last-armhf
cd $W
python3 - <<'PY'
p='setup-rs/crates/port/src/rx.rs'; s=open(p).read()
old='''    if b.len() < 4 || !b[..4].iter().all(u8::is_ascii_digit) || b.get(4) != Some(&b'.') {
        return None;
    }
    let mut i = 5;
'''
new='''    let y = digits(0);      // (2017.4.40f1, and 5.6.4p2)
    if !(y == 4 || s.starts_with("5.")) || b.get(y) != Some(&b'.') {
        return None;
    }
    let mut i = y + 1;
'''
if new not in s:
    assert s.count(old)==1; s=s.replace(old,new)
    t='assert!(unity_version("2019.4.8f1")'; assert s.count(t)==1
    s=s.replace(t,'assert!(unity_version("5.6.4p2") && donor("donor-5.6.4p2-mono-armv7.apk").is_some());\n        '+t)
    open(p,'w').write(s)
PY
git diff > /mnt/d/Projetos/ports/foxnforests/src/pmunity-unity5.patch
source ~/.cargo/env 2>/dev/null || true
export CARGO_TARGET_DIR=$HOME/gk/target-pmu-fox
cd setup-rs
cargo build --release --offline -p pmu 2>&1 | tail -3
ls -la $CARGO_TARGET_DIR/release/pmu
grep -n '^name' crates/port/Cargo.toml
cargo test --release --offline --manifest-path crates/port/Cargo.toml rx 2>&1 | tail -15
