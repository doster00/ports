cd ~/gk/portmaster-unity
git show last-armhf --stat --oneline | head -3
git log --oneline -1 last-armhf
~/gk/target-pmu/release/pmu --version 2>&1 | head -2
ls ~/gk/ | head -40
git grep -n "step_player\|\.step_player" last-armhf -- '*.sh' '*.rs' '*.py' | head -10
git grep -n -i "player.json\|DONOR\b\|donors/" last-armhf -- tools/port/setup* setup-rs 2>/dev/null | head -20
