#!/bin/bash
set -eu
python3 - <<'PY'
import json
from pathlib import Path
p=Path('/home/ark/rdr-software/root/usr/share/vulkan/icd.d/lvp_icd.json')
d=json.loads(p.read_text());d['ICD']['library_path']='/home/ark/rdr-software/root/usr/lib/aarch64-linux-gnu/libvulkan_lvp.so'
Path('/home/ark/rdr-software/lvp.json').write_text(json.dumps(d))
PY
VK_DRIVER_FILES=/home/ark/rdr-software/lvp.json vulkaninfo > /home/ark/rdr-software/gpu.txt 2>/home/ark/rdr-software/errors.txt
grep -E 'deviceName|descriptorIndexing |runtimeDescriptorArray |descriptorBindingPartiallyBound ' /home/ark/rdr-software/gpu.txt
