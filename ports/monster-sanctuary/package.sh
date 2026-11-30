#!/bin/bash
# Ajusta o port.toml, regenera e empacota o Monster Sanctuary (WSL): tr -d '\r' < package.sh | bash
set -eo pipefail
source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
MS=/mnt/d/Projetos/ports/monster-sanctuary
G="/mnt/c/Program Files (x86)/Steam/steamapps/content/app_814370/depot_814372"
P=~/gk/ports/monstersanctuary
cd $P
[ -f port.toml.orig ] || cp port.toml port.toml.orig
sed -i 's/^porter = \[\]/porter = ["doster00"]/; s/^genres = \[\]/genres = ["rpg", "adventure"]/; s/^availability = "free"/availability = "full"/; s/^publisher = ""/publisher = "Team17"/; s/^release_date = ""/release_date = "2019-12-09"/' port.toml
sed -i 's#^desc = ""#desc = "Monster-taming RPG and metroidvania: explore the sanctuary, collect monsters and fight in 3-on-3 turn-based battles."#' port.toml
grep -n -E '^(porter|genres|availability|publisher|release_date|desc) ' port.toml
cd ~/gk/ports && PYTHONPATH=~/gk/portmaster-unity/convert python -m pmunity port new monstersanctuary --data "$G" > /tmp/ms-new.txt 2>&1 || { tail -30 /tmp/ms-new.txt; exit 1; }
cd $P
PMUNITY=~/gk/portmaster-unity DONORS=$MS/donors PYTHON=python bash ./package.sh 2>&1 | grep -v -E '^  - ' | tail -25
ls -la out/
cp out/monstersanctuary.zip $MS/
