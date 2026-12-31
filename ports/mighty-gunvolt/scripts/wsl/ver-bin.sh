#!/bin/bash
cd ~/mgv/run-data; ls -la nvn-mgv-* | head -30
for f in nvn-mgv-control-*; do echo "== $f"; python3 -I - "$f" <<'PY'
import sys,struct,re
d=open(sys.argv[1],'rb').read()
print(len(d), [hex(struct.unpack_from('<I',d,o)[0]) for o in range(0,0x40,4)])
for m in re.finditer(rb'[\x20-\x7e\n\t]{6,}',d): print('  str',repr(m.group()[:120]))
PY
done
