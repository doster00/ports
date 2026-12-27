"""Lista identificadores e strings de um .gdc (GDScript binário v100, Godot 4.3+, zstd). Uso: gdc_ids.py <arq.gdc>"""
import re, struct, sys
from compression import zstd
d = open(sys.argv[1], 'rb').read(); ver, size = struct.unpack_from('<II', d, 4)
u = zstd.decompress(d[12:]) if size else d[12:]
n_id = struct.unpack_from('<I', u, 0)[0]; off = 20; ids = []
for i in range(n_id):
    L = struct.unpack_from('<I', u, off)[0]; off += 4
    ids.append(''.join(chr(struct.unpack_from('<I', u, off + 4*j)[0] ^ 0xb6b6b6b6) for j in range(L))); off += 4*L
print('IDS:', ' '.join(ids))
print('STR:', sorted(set(m.decode() for m in re.findall(rb'[ -~]{5,}', u[off:]))))
