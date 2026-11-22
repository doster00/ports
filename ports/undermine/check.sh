#!/bin/bash
source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
cd ~/gk/portmaster-unity/convert
G=/mnt/d/Projetos/ports/undermine/game/UnderMine
python -m pmunity version "$G/UnderMine_Data"
python -m pmunity port check "$G" 2>&1 | tee ~/gk/undermine-check.txt
echo "exit=${PIPESTATUS[0]}"
cp ~/gk/undermine-check.txt /mnt/d/Projetos/ports/undermine/port-check.txt
