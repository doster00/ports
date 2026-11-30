#!/bin/bash
# Gera o port do Monster Sanctuary (WSL). Rodar: tr -d '\r' < portnew.sh | bash
set -e
source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
G="/mnt/c/Program Files (x86)/Steam/steamapps/content/app_814370/depot_814372"
mkdir -p ~/gk/ports
cd ~/gk/ports && PYTHONPATH=~/gk/portmaster-unity/convert python -m pmunity port new monstersanctuary --data "$G" 2>&1 | grep -v '^\.\.' | tail -40
ls ~/gk/ports/monstersanctuary
