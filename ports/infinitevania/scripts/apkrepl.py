#!/usr/bin/env python3
# apkrepl.py APK BACKUP ENTRY=FILE ... : troca entradas do APK (mantém compressão; STORE alinhado em 4)
import os, sys, zipfile, struct, shutil
apk, bak = sys.argv[1:3]
repl = dict(a.split('=', 1) for a in sys.argv[3:])
if not os.path.exists(bak): shutil.copy2(apk, bak)
src = bak; tmp = apk + '.tmp'
with zipfile.ZipFile(src) as zs, zipfile.ZipFile(tmp, 'w', allowZip64=False) as z:
    infos = zs.infolist()
    names = {i.filename for i in infos}
    for k in repl: assert k in names, k
    for i in infos:
        data = open(repl[i.filename], 'rb').read() if i.filename in repl else zs.read(i)
        zi = zipfile.ZipInfo(i.filename, date_time=i.date_time)
        zi.compress_type = i.compress_type; zi.external_attr = i.external_attr
        if i.compress_type == zipfile.ZIP_STORED:
            off = z.fp.tell() + 30 + len(i.filename.encode())
            pad = (-(off + 4)) % 4
            zi.extra = struct.pack('<HH', 0xD935, pad) + b'\0' * pad
        z.writestr(zi, data)
with zipfile.ZipFile(tmp) as z, open(tmp, 'rb') as f:
    assert len(z.infolist()) == len(infos)
    for i in z.infolist():
        if i.compress_type == zipfile.ZIP_STORED:
            f.seek(i.header_offset); h = f.read(30); n, e = struct.unpack_from('<HH', h, 26)
            assert (i.header_offset + 30 + n + e) % 4 == 0, i.filename
    for k, v in repl.items(): assert z.read(k) == open(v, 'rb').read(), k
    assert z.testzip() is None
os.replace(tmp, apk)
print('ok', apk, os.path.getsize(apk))
