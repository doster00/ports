#!/usr/bin/env python3
"""Monta uma imagem RomFS (formato Horizon, nível 3) a partir de uma pasta extraída.
O SDK do próprio jogo faz o parse; o carregador só serve bytes (fsp-srv OpenDataStorageByCurrentProcess).
Uso: romfs_build.py <pasta_romfs> <saida.section> [--omit PREFIXO ...]
Grava também <saida>.json com tamanho e lista de arquivos. GPL3 (parte do adaptador torchlight2-nx)."""
import json, os, struct, sys

EMPTY = 0xFFFFFFFF
DATA_OFF = 0x200
BIG = 1 << 20


def rhash(parent, name):
    h = parent ^ 123456789
    for c in name:
        h = ((h >> 5) | (h << 27)) & 0xFFFFFFFF
        h ^= c
    return h


def bucket_count(n):
    if n < 3:
        return 3
    if n < 19:
        return n | 1
    while any(n % p == 0 for p in (2, 3, 5, 7, 11, 13, 17)):
        n += 1
    return n


def align(x, a):
    return (x + a - 1) & ~(a - 1)


class Dir:
    def __init__(self, name, parent):
        self.name, self.parent, self.dirs, self.files, self.off = name, parent, [], [], 0


def build(src, out, omit=()):
    root = Dir(b"", None)

    def walk(d, path, rel):
        for e in sorted(os.listdir(path), key=lambda s: s.encode()):
            p = os.path.join(path, e)
            r = (rel + "/" + e).lstrip("/")
            if any(r.upper().startswith(o.upper()) for o in omit):
                continue
            if os.path.isdir(p):
                sub = Dir(e.encode(), d)
                d.dirs.append(sub)
                walk(sub, p, r)
            else:
                d.files.append([e.encode(), p, os.path.getsize(p), 0, 0, r])
    walk(root, src, "")

    dirs, files = [], []

    def order(d):  # pré-ordem: offsets de diretório
        dirs.append(d)
        for s in d.dirs:
            order(s)
    order(root)
    off = 0
    for d in dirs:
        d.off = off
        off += 0x18 + align(len(d.name), 4)
    dir_meta_size = off
    off = 0
    data = 0
    for d in dirs:
        for f in d.files:
            f[3] = off
            off += 0x20 + align(len(f[0]), 4)
            data = align(data, 0x10)
            if f[2] >= BIG:  # arquivos grandes começam em página no .section: o carregador pode mapeá-los (mmap)
                data = align(DATA_OFF + data, 0x1000) - DATA_OFF
            f[4] = data
            data += f[2]
            files.append((d, f))
    file_meta_size = off
    data_size = data

    nd, nf = bucket_count(len(dirs)), bucket_count(len(files))
    dhash, fhash = [EMPTY] * nd, [EMPTY] * nf
    dnext, fnext = {}, {}
    for d in dirs:
        pk = d.parent.off if d.parent else 0
        b = rhash(pk, d.name) % nd
        dnext[d.off] = dhash[b]
        dhash[b] = d.off
    for d, f in files:
        b = rhash(d.off, f[0]) % nf
        fnext[f[3]] = fhash[b]
        fhash[b] = f[3]

    dmeta = bytearray(dir_meta_size)
    for d in dirs:
        sib = EMPTY
        if d.parent:
            i = d.parent.dirs.index(d)
            sib = d.parent.dirs[i + 1].off if i + 1 < len(d.parent.dirs) else EMPTY
        child = d.dirs[0].off if d.dirs else EMPTY
        cfile = d.files[0][3] if d.files else EMPTY
        struct.pack_into("<IIIIII", dmeta, d.off, d.parent.off if d.parent else 0, sib, child, cfile, dnext[d.off], len(d.name))
        dmeta[d.off + 0x18:d.off + 0x18 + len(d.name)] = d.name
    fmeta = bytearray(file_meta_size)
    for d, f in files:
        i = d.files.index(f)
        sib = d.files[i + 1][3] if i + 1 < len(d.files) else EMPTY
        struct.pack_into("<IIQQII", fmeta, f[3], d.off, sib, f[4], f[2], fnext[f[3]], len(f[0]))
        fmeta[f[3] + 0x20:f[3] + 0x20 + len(f[0])] = f[0]

    t = align(DATA_OFF + data_size, 4)
    dho, dmo = t, t + nd * 4
    fho = align(dmo + dir_meta_size, 4)
    fmo = fho + nf * 4
    end = fmo + file_meta_size
    hdr = struct.pack("<10Q", 0x50, dho, nd * 4, dmo, dir_meta_size, fho, nf * 4, fmo, file_meta_size, DATA_OFF)

    tmp = out + ".tmp"
    with open(tmp, "wb") as o:
        o.write(hdr.ljust(DATA_OFF, b"\0"))
        for d, f in files:
            o.seek(DATA_OFF + f[4])
            with open(f[1], "rb") as i:
                while True:
                    b = i.read(8 << 20)
                    if not b:
                        break
                    o.write(b)
        o.seek(dho)
        o.write(struct.pack(f"<{nd}I", *dhash))
        o.write(dmeta)
        o.seek(fho)
        o.write(struct.pack(f"<{nf}I", *fhash))
        o.write(fmeta)
        o.truncate(end)
    os.replace(tmp, out)
    json.dump({"size": end, "files": len(files), "dirs": len(dirs), "omit": list(omit),
               "list": [[f[5], f[2]] for _, f in files]}, open(out + ".json", "w"), indent=0)
    print(f"ROMFS {out} size={end} files={len(files)} dirs={len(dirs)}")


if __name__ == "__main__":
    a = sys.argv[1:]
    omit = []
    while "--omit" in a:
        i = a.index("--omit")
        omit.append(a[i + 1])
        del a[i:i + 2]
    build(a[0], a[1], omit)
