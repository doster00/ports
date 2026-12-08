set -euo pipefail
port=/mnt/d/Projetos/ports/absolum
work="$port/build/nvn"
dump=${DOWNLOADS:-/mnt/c/Downloads}/abs_out
repo=~/sw/droidplay-core
mkdir -p "$work/romfs"
cp "$dump/romfs/shaders.nx.bin" "$work/romfs/"
cd "$repo"
DM_GAMES_DIR="$port/profiles" DM_GAME=0100A83022A22000 ~/sw/venv-dm/bin/python dm/gfx/tools/shader_split.py \
    "$work/romfs" "$dump/exefs/main" "$work/pkg" "$work/map.tsv" "$work/facts.tsv" "$work/pairs.tsv" "$work/pso.tsv" \
    > "$work/split.log" 2>&1
tail -n 15 "$work/split.log"
