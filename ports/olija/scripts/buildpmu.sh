set -e
export PATH="$HOME/.cargo/bin:$PATH"
cd ~/gk/portmaster-unity/setup-rs
CARGO_TARGET_DIR=~/gk/target-pmu-armhf cargo build --release -p pmu 2>&1 | tail -3
ls -la ~/gk/target-pmu-armhf/release/pmu
