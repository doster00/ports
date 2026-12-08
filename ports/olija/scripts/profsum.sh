set -e
export PATH="$HOME/.cargo/bin:$PATH"
cd ~/gk/portmaster-unity/setup-rs
[ -x ~/gk/target-pmu-armhf/release/pmu-dev ] || CARGO_TARGET_DIR=~/gk/target-pmu-armhf cargo build --release -p devtools 2>&1 | tail -2
ls ~/gk/target-pmu-armhf/release/ | grep -v '\.d$' | head
D=$(ls ~/gk/target-pmu-armhf/release/pmu-dev ~/gk/target-pmu-armhf/release/devtools 2>/dev/null | head -1)
$D profsum "$1" 2>&1 | head -80
