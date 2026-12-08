cd ~/gk/portmaster-unity
git grep -n -i "player" last-armhf -- 'tools/port/templates/*' 'setup-rs/pmu/src/setup*' 2>/dev/null | grep -i -E "donor|fetch|player_dir|PLAYER" | head -30
git ls-tree -r --name-only last-armhf | grep -i -E "patchscript|setup\.sh|templates/" | head -20
