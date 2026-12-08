#!/bin/bash
source ~/gk/venv/bin/activate
export PMUNITY_REPO=~/gk/portmaster-unity PMUNITY=~/gk/portmaster-unity
P=~/gk/target-pmu-host/release/pmu
$P player fetch --help 2>&1 | head -20
$P player url 2020.3.21f1 2>&1 | head
