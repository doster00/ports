#!/bin/bash
export PATH=$HOME/.cargo/bin:$PATH
cd ~/gk/pmu-main/setup-rs
rustup target list --installed
which zig || ls ~/.local/bin 2>/dev/null | grep -i zig
start=$(date +%s)
# x86_64 do PC (port check/new/package)
CARGO_TARGET_DIR=~/gk/target-pmu-host cargo build -q --locked --release -p pmu > ~/gk/dredge/native-host.log 2>&1
echo "host rc=$? $(( $(date +%s)-start ))s"; tail -3 ~/gk/dredge/native-host.log
ls -la ~/gk/target-pmu-host/release/pmu
