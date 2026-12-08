#!/bin/bash
set -eu

port_dir=$(cd -- "$(dirname -- "$0")/absolum" && pwd)
cd "$port_dir"
exec > "$port_dir/log.txt" 2>&1

test "$(uname -m)" = aarch64
test -f romfs/shaders.nx.bin
test -f nvn/patched/main.fixups.tsv
test -d nvn/spv

export DM_ROMFS="$port_dir/romfs"
export DM_SPV_DIR="$port_dir/nvn/spv"
export DM_SAVE="$port_dir/nvn/saves"
export DM_VK_POOL=0 DM_AUDIO=1
mkdir -p "$DM_SAVE"
chmod +x bin/absolum-nvn
ulimit -c 0
exec ./bin/absolum-nvn nvn/patched
