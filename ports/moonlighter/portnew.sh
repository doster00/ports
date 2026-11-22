#!/bin/bash
set -e
source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
cd ~/gk/portmaster-unity/convert
G=/mnt/d/Projetos/ports/moonlighter/gog/Moonlighter
mkdir -p ~/gk/ports
cd ~/gk/portmaster-unity/convert
cd ~/gk/ports && PYTHONPATH=~/gk/portmaster-unity/convert python -m pmunity port new moonlighter --data "$G" 2>&1 | tail -40
ls ~/gk/ports/moonlighter
ls ~/gk/portmaster-unity/tools/port/out 2>/dev/null
ls ~/gk/portmaster-unity/tools/port/out/pmu 2>/dev/null
