#!/bin/bash
source ~/gk/venv/bin/activate
python3 - <<'PY'
import re
for p in ['/home/usuario/gk/infinitevania/game/Infinitevania_Data/Managed/Assembly-CSharp.dll','/tmp/ivo/Assembly-CSharp.dll']:
    d=open(p,'rb').read()
    print(p.split('/')[-2], 'CoreLib' , b'System.Private.CoreLib' in d, 'System.Runtime', b'System.Runtime\x00' in d)
PY
sha256sum /tmp/ivo/Assembly-CSharp.dll
cp /tmp/ivo/Assembly-CSharp.dll /mnt/d/Projetos/ports/infinitevania/build/wpatch/ivpatch-pc.dll
cp ~/gk/ivpatch-build/out/ivpatch /mnt/d/Projetos/ports/infinitevania/build/ivpatch-arm64
