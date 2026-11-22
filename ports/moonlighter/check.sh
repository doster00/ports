#!/bin/bash
source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
cd ~/gk/portmaster-unity/convert
G=/mnt/d/Projetos/ports/moonlighter/gog/Moonlighter
python -m pmunity version "$G/Moonlighter_Data"
python -m pmunity port check "$G" 2>&1 | tee ~/gk/moonlighter-check.txt
echo "exit=${PIPESTATUS[0]}"
cp ~/gk/moonlighter-check.txt /mnt/d/Projetos/ports/moonlighter/port-check.txt
