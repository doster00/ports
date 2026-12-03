#!/bin/bash
export PATH=$HOME/.cargo/bin:$PATH
cd ~/gk/pmu-main/setup-rs
start=$(date +%s)
CARGO_TARGET_DIR=~/gk/target-pmu-zig cargo zigbuild -q --locked --release --target aarch64-unknown-linux-musl -p pmu > ~/gk/dredge/native-arm.log 2>&1
echo "arm rc=$? $(( $(date +%s)-start ))s"; tail -3 ~/gk/dredge/native-arm.log
ls -la ~/gk/target-pmu-zig/aarch64-unknown-linux-musl/release/pmu && file ~/gk/target-pmu-zig/aarch64-unknown-linux-musl/release/pmu
