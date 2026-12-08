"""Troca um arquivo dentro do APK do pmunity mantendo tudo 'stored' e alinhado (.so em 4096, resto em 4).
uso: apkreplace.py <apk in> <apk out> <nome no zip> <arquivo novo>"""
import sys, zipfile
src, dst, name, new = sys.argv[1:5]
zi = zipfile.ZipFile(src)
with open(dst, 'wb') as f:
    zo = zipfile.ZipFile(f, 'w', zipfile.ZIP_STORED)
    for e in zi.infolist():
        data = open(new, 'rb').read() if e.filename == name else zi.read(e)
        ne = zipfile.ZipInfo(e.filename, e.date_time); ne.compress_type = zipfile.ZIP_STORED; ne.external_attr = e.external_attr
        align = 4096 if e.filename.endswith('.so') else 4
        hdr = 30 + len(e.filename.encode())
        pad = (-(f.tell() + hdr)) % align
        ne.extra = b'\0' * pad if pad == 0 or pad >= 4 else b'\0' * (pad + align)
        if len(ne.extra) and len(ne.extra) < 4: ne.extra = b''
        # extra precisa de cabeçalho válido p/ alguns leitores: usa id 0xd935 (zipalign) com tamanho
        if ne.extra:
            n = len(ne.extra) - 4
            ne.extra = (0xd935).to_bytes(2, 'little') + n.to_bytes(2, 'little') + b'\0' * n
        zo.writestr(ne, data)
    zo.close()
z = zipfile.ZipFile(dst); assert z.testzip() is None
bad = [i.filename for i in z.infolist() if i.filename.endswith('.so') and (i.header_offset + 30 + len(i.filename.encode()) + len(i.extra)) % 4096]
print('ok', name, 'so desalinhados:', bad)
