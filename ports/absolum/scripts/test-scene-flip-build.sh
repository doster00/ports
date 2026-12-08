#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
shader=ca9ce01496c754a2
source="build/nvn/spv/$shader.spv"
echo "9010a9ccebd4385e3ec82f08aca9c1e5145c282036e6b6a023f4845fb8f34f67  $source" | sha256sum --check
out=build/scene-flip
mkdir -p "$out"
spirv-dis "$source" -o "$out/original.spvasm"
python3 - "$out" <<'PY'
from pathlib import Path
import sys
out = Path(sys.argv[1])
assembly = (out / 'original.spvasm').read_text()
anchor = 'OpStore %48 %371'
if assembly.count(anchor) != 1:
    raise SystemExit('Unexpected scene shader input')
# Reflect the scene UV before calculating the filter offsets.
assembly = assembly.replace(anchor, '%scene_v = OpFSub %float %float_1 %371\n               OpStore %48 %scene_v')
(out / 'trial.spvasm').write_text(assembly)
PY
spirv-as --target-env vulkan1.1 "$out/trial.spvasm" -o "$out/$shader.spv"
spirv-val --target-env vulkan1.1 "$out/$shader.spv"
sha256sum "$out/$shader.spv"
