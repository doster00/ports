#!/bin/bash
# Monta o Olija no PC (rota android armv7, player oficial baixado por `pmu player fetch`) para copiar ao R36S.
set -euo pipefail
repo=~/gk/portmaster-unity
pmu=~/gk/target-pmu-armhf/release/pmu
work=~/gk/olija-work
G=$work/olija
export PATH="$HOME/.dotnet:$HOME/.cargo/bin:$PATH" DOTNET_ROOT="$HOME/.dotnet" PYTHONPATH="$repo/convert"
source ~/gk/venv/bin/activate
export PMU_TPK=$(python -c "import UnityPy,os;print(os.path.join(os.path.dirname(UnityPy.__file__),'resources','lzma.tpk'))")
rm -rf "$work"; mkdir -p "$work"
cp -r ~/gk/ports/olija/olija "$G"
mkdir -p "$G/gamedata"; cp -r ~/gk/olija/game/Olija_Data "$G/gamedata/"
W=$G/gamedata/.setup; mkdir -p "$W"
$pmu player fetch 2020.3.21f1 "$W/player" --backend mono --abi armeabi-v7a 2>&1 | tail -2
touch "$W/.step_player"
cp "$pmu" "$G/setup/pmu"
cp "$repo/tools/hlslcc/out/pmhlslcc" "$G/setup/pmhlslcc"
printf '#!/bin/sh\nexec "%s" "%s" "$@"\n' "$DOTNET_ROOT/dotnet" "$repo/tools/asmpatch/out/any/asmpatch.dll" > "$G/setup/asmpatch"; chmod +x "$G/setup/asmpatch"
printf '\nWINBCL=off\n' >> "$G/setup/setup.env"
exec > >(tee /mnt/d/Projetos/ports/olija/build.log) 2>&1
GAMEDIR="$G" DEVICE_ARCH=aarch64 controlfolder="$work" bash "$G/setup/patchscript"
test -f "$G/.setup_done"
cp "$repo/runtime/host/out/ua_host" "$G/"
du -sh "$G"; ls "$G"
