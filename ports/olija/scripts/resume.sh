#!/bin/bash
# Retoma o setup local do Olija (pasta já montada por build.sh).
set -euo pipefail
repo=~/gk/portmaster-unity
work=~/gk/olija-work
G=$work/olija
export PATH="$HOME/.dotnet:$HOME/.cargo/bin:$PATH" DOTNET_ROOT="$HOME/.dotnet" PYTHONPATH="$repo/convert"
source ~/gk/venv/bin/activate
export PMU_TPK=$(python -c "import UnityPy,os;print(os.path.join(os.path.dirname(UnityPy.__file__),'resources','lzma.tpk'))")
exec > >(tee -a /mnt/d/Projetos/ports/olija/build.log) 2>&1
GAMEDIR="$G" DEVICE_ARCH=aarch64 controlfolder="$work" bash "$G/setup/patchscript"
test -f "$G/.setup_done"
cp "$repo/runtime/host/out/ua_host" "$G/"
du -sh "$G"; ls "$G"
