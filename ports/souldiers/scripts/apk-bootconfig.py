"""WSL/PC: copia o APK trocando linhas do assets/bin/Data/boot.config (mesma ordem, compressao e alinhamento de scripts/swap-dll.py).
uso: apk-bootconfig.py <apk> <saida> -chave [-chave2 ...]   (tira as linhas que comecam com 'chave=')"""
import sys, zipfile, os
src, out = sys.argv[1:3]; drop = [a[1:] + "=" for a in sys.argv[3:] if a.startswith("-")]
E = "assets/bin/Data/boot.config"; z = zipfile.ZipFile(src); raw = open(src, "rb")
old_bc = z.read(E).decode(); new_bc = "".join(l for l in old_bc.splitlines(True) if not any(l.startswith(d) for d in drop))
assert new_bc != old_bc, "nada mudou"
with zipfile.ZipFile(out, "w") as o:
    for i in z.infolist():
        raw.seek(i.header_offset + 26); b = raw.read(4); old = i.header_offset + 30 + int.from_bytes(b[:2], "little") + int.from_bytes(b[2:], "little")
        d = new_bc.encode() if i.filename == E else z.read(i)
        e = zipfile.ZipInfo(i.filename, i.date_time); e.compress_type = i.compress_type; e.external_attr = i.external_attr
        if i.compress_type == 0:
            al = 4096 if old % 4096 == 0 else 4; at = o.fp.tell() + 30 + len(i.filename.encode()); pad = -at % al
            if pad and pad < 4: pad += al
            e.extra = (b"\x35\xd9" + (pad - 4).to_bytes(2, "little") + bytes(pad - 4)) if pad else b""
        o.writestr(e, d)
t = zipfile.ZipFile(out); assert t.testzip() is None and t.namelist() == z.namelist(); print(new_bc); print("ok", os.path.getsize(out))
