from pathlib import Path
import re
p = Path(r'\\wsl.localhost\Ubuntu-26.04\home\doster00\sw\aw-patched\main.patched.bin')
for m in re.finditer(rb'[ -~]{5,100}', p.read_bytes()):
    if re.search(rb'scanline|crt|bloom|distortion|render.?scale|v.?sync|graphics', m[0], re.I):
        print(hex(m.start()), m[0].decode())
