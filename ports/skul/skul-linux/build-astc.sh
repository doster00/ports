set -euo pipefail
project=/mnt/d/Projetos/ports/skul-linux
repo="$HOME/gk/portmaster-unity"
profile=${1:-astc}
case "$profile" in
    astc|r36s|r36s-readable) ;;
    *) printf 'Unknown build profile: %s\n' "$profile" >&2; exit 2 ;;
esac
work=$(cat "$project/$profile-build-location.txt")
game="$work/skul-linux"
pmu="$HOME/gk/target-pmu/release/pmu"
export PATH="$HOME/.dotnet:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
export PYTHONPATH="$repo/convert"
for i in $(seq 1 120); do
    if [ -x "$pmu" ] && [ -f "$game/gamedata/.setup/.step_player" ]; then break; fi
    sleep 2
done
test -x "$pmu"
test -f "$game/gamedata/.setup/.step_player"
test -d "$game/setup"
exec > >(tee "$project/$profile-build.log") 2>&1
printf 'Variant workspace: %s\n' "$work"
cp "$pmu" "$game/setup/pmu"
printf '#!/bin/sh\nexec "%s" "%s" "$@"\n' "$DOTNET_ROOT/dotnet" "$repo/tools/asmpatch/out/any/asmpatch.dll" > "$game/setup/asmpatch"
printf '\nWINBCL=off\n' >> "$game/setup/setup.env"
python3 - "$game/setup/convert.json" "$profile" <<'PY'
import json, sys
from pathlib import Path
path = Path(sys.argv[1])
config = json.loads(path.read_text())
if "textures" not in config["steps"]:
    config["steps"].append("textures")
config["textures"] = {
    "block": [4, 4],
    "scale": 1.0,
    "quality": "fast",
    "exact_names": "(?i)(sdf|font|tmpro|glyph|textmesh)",
    "threads": 6,
    "spill_mb": 64,
}
if sys.argv[2] == "r36s":
    config["textures"].update(block=[6, 6], scale=0.5)
if sys.argv[2] == "r36s-readable":
    config["textures"].update(scale=0.5, quality="medium")
path.write_text(json.dumps(config, indent=1) + "\n")
print(path.read_text(), end="")
PY
cp "$game/setup/convert.json" "$project/$profile-convert.json"
GAMEDIR="$game" DEVICE_ARCH=aarch64 controlfolder="$work" bash "$game/setup/patchscript"
test -f "$game/.setup_done"
python3 "$project/skul-local-profile.py" "$game/Skul.apk"
cp "$repo/runtime/host/out/ua_host" "$game/"
python3 - "$game/Skul.apk" <<'PY'
import sys, zipfile
with zipfile.ZipFile(sys.argv[1]) as apk:
    if apk.testzip() is not None:
        raise SystemExit("Invalid APK checksum")
PY
touch "$work/.astc-ready"
printf 'ASTC variant ready: %s\n' "$work"
du -sh "$game"
