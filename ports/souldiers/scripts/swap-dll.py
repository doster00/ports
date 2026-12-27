"""WSL: troca um DLL dentro do Souldiers.apk instalado (mesma ordem, compressao e alinhamento). uso: swap-dll.py <apk> <saida> <dll>..."""
import sys, zipfile, os
src, out = sys.argv[1:3]; new = {'assets/bin/Data/Managed/' + os.path.basename(p): open(p, 'rb').read() for p in sys.argv[3:]}; n = 0
z = zipfile.ZipFile(src); raw = open(src, 'rb')
with zipfile.ZipFile(out, 'w') as o:
    for i in z.infolist():
        raw.seek(i.header_offset + 26); b = raw.read(4); old = i.header_offset + 30 + int.from_bytes(b[:2], 'little') + int.from_bytes(b[2:], 'little')
        d = z.read(i)
        if i.filename in new: d = new[i.filename]; n += 1
        e = zipfile.ZipInfo(i.filename, i.date_time); e.compress_type = i.compress_type; e.external_attr = i.external_attr
        if i.compress_type == 0:
            al = 4096 if old % 4096 == 0 else 4; at = o.fp.tell() + 30 + len(i.filename.encode()); pad = -at % al
            if pad and pad < 4: pad += al
            e.extra = (b'\x35\xd9' + (pad - 4).to_bytes(2, 'little') + bytes(pad - 4)) if pad else b''
        o.writestr(e, d)
assert n == len(new), n; t = zipfile.ZipFile(out); assert t.testzip() is None and all(t.read(k) == v for k, v in new.items()) and t.namelist() == z.namelist(); print('ok', os.path.getsize(out))
