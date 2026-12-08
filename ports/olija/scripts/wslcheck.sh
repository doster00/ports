cd ~/gk/portmaster-unity && git log --oneline -3 && git status -sb | head -3 && git tag | tail -5
ls ~/gk/target-pmu-host/release/pmu && ~/gk/target-pmu-host/release/pmu --help 2>&1 | head -30
~/gk/target-pmu-host/release/pmu player --help 2>&1 | head -20
ls ~/gk/ports
