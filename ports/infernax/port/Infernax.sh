#!/bin/bash
set -eu

port_dir=$(cd -- "$(dirname -- "$0")/infernax" && pwd)
cd "$port_dir"
exec > "$port_dir/log.txt" 2>&1

if [ "$(uname -m)" != aarch64 ] ||
   [ ! -f "$port_dir/bin/infernax-nvn" ] ||
   [ ! -f "$port_dir/nvn/patched/main.patched.bin" ] ||
   [ ! -d "$port_dir/nvn/spv" ] ||
   [ ! -d "$port_dir/gamedata/romfs" ]; then
    echo "Infernax exige Linux AArch64, o runtime, os shaders e dados Switch extraídos pelo usuário."
    exit 1
fi

export DM_ROMFS="${DM_ROMFS:-$port_dir/gamedata/romfs}"
export DM_SPV_DIR="$port_dir/nvn/spv"
export DM_SAVE="${DM_SAVE:-$port_dir/saves}"
export DM_VK_POOL=0 DM_AUDIO=1
export DM_OPMODE="${DM_OPMODE:-0}"
echo "DM_OPMODE=$DM_OPMODE"
mkdir -p "$DM_SAVE"
chmod +x "$port_dir/bin/infernax-nvn"
ulimit -c 0
exec ./bin/infernax-nvn nvn/patched
