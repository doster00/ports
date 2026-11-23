#!/usr/bin/env python3
# repatch.py APK ASMPATCH WORK : aplica asmpatch unity-object-null as DLLs do APK e remonta
# (zip STORE, zip32, dados alinhados em 4 como o _write_zip do pmunity). O APK original fica em APK.orig.
import os, sys, zipfile, struct, shutil, subprocess
apk, asmpatch, work = sys.argv[1:4]
orig = apk + '.orig'
if not os.path.exists(orig):
    shutil.copy2(apk, orig)
src = orig
mi, mo = os.path.join(work, 'Managed'), os.path.join(work, 'out')
shutil.rmtree(work, ignore_errors=True); os.makedirs(mi); os.makedirs(mo)
P = 'assets/bin/Data/Managed/'
with zipfile.ZipFile(src) as z:
    infos = z.infolist()
    for i in infos:
        if i.filename.startswith(P) and not i.filename.endswith('/') and '/' not in i.filename[len(P):]:
            open(os.path.join(mi, i.filename[len(P):]), 'wb').write(z.read(i))
r = subprocess.run([asmpatch, '--only=unity-object-null', '--with=unity-object-null', mi, mo])
print('asmpatch exit', r.returncode)
changed = sorted(os.listdir(mo))
print('changed:', changed)
if r.returncode != 0 or not changed:
    sys.exit('nada aplicado; APK intocado')
tmp = apk + '.tmp'
with zipfile.ZipFile(src) as zs, zipfile.ZipFile(tmp, 'w', compression=zipfile.ZIP_STORED, allowZip64=False) as z:
    for i in infos:
        name = i.filename
        rel = name[len(P):] if name.startswith(P) else None
        data = open(os.path.join(mo, rel), 'rb').read() if rel in changed else zs.read(i)
        zi = zipfile.ZipInfo(name, date_time=i.date_time)
        zi.compress_type = zipfile.ZIP_STORED
        zi.external_attr = i.external_attr
        off = z.fp.tell() + 30 + len(name.encode())
        pad = (-(off + 4)) % 4
        zi.extra = struct.pack('<HH', 0xD935, pad) + b'\0' * pad
        z.writestr(zi, data)
# conferencia: tudo STORE, dados alinhados, conteudo igual ao esperado
with zipfile.ZipFile(tmp) as z, open(tmp, 'rb') as f:
    assert len(z.infolist()) == len(infos)
    for i in z.infolist():
        assert i.compress_type == zipfile.ZIP_STORED and i.file_size == i.compress_size, i.filename
        f.seek(i.header_offset); h = f.read(30); n, e = struct.unpack_from('<HH', h, 26)
        assert (i.header_offset + 30 + n + e) % 4 == 0, i.filename
    for c in changed:
        assert z.read(P + c) == open(os.path.join(mo, c), 'rb').read(), c
os.replace(tmp, apk)
print('APK remontado:', apk, os.path.getsize(apk))
