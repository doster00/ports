#!/usr/bin/env python3
"""Monta uma imagem RomFS crua (formato do Switch, cabeçalho 0x50) a partir de uma pasta.

O runtime NextOS entrega essa imagem ao nn::fs do próprio jogo (MountRom), que a lê pelas tabelas de hash.
Uso: mkromfs.py <pasta> <saída.img>
"""
import struct
import sys
from pathlib import Path

EMPTY = 0xFFFFFFFF
DATA_OFFSET = 0x200


def path_hash(parent, name):
    h = (parent ^ 123456789) & 0xFFFFFFFF
    for c in name:
        h = (((h >> 5) | (h << 27)) & 0xFFFFFFFF) ^ c
    return h


def bucket_count(n):
    if n < 3:
        return 3
    if n < 19:
        return n | 1
    c = n
    while any(c % d == 0 for d in range(2, 17)):
        c += 1
    return c


def align(x, a):
    return (x + a - 1) & -a


def build(root):
    root = Path(root)
    # Diretórios em largura; root no offset 0.
    dirs = [{"path": root, "name": b"", "parent": None}]
    files = []
    i = 0
    while i < len(dirs):
        d = dirs[i]
        d["children"], d["files"] = [], []
        for p in sorted(d["path"].iterdir(), key=lambda p: p.name.encode("utf-8")):
            if p.is_dir():
                d["children"].append(len(dirs))
                dirs.append({"path": p, "name": p.name.encode("utf-8"), "parent": i})
            elif p.is_file():
                d["files"].append(len(files))
                files.append({"path": p, "name": p.name.encode("utf-8"), "parent": i, "size": p.stat().st_size})
        i += 1
    # Offsets nas tabelas de metadados.
    off = 0
    for d in dirs:
        d["off"] = off
        off += 0x18 + align(len(d["name"]), 4)
    dir_meta_size = off
    off = 0
    data = 0
    for f in files:
        f["off"] = off
        off += 0x20 + align(len(f["name"]), 4)
        if f["size"] >= (1 << 20):  # arquivos grandes em página de 4 KiB: o runtime pode mapeá-los (CC_ROMFS_MMAP)
            data = align(DATA_OFFSET + data, 0x1000) - DATA_OFFSET
        f["data"] = data
        data = align(data + f["size"], 0x10)
    file_meta_size = off
    data_size = data

    dbk, fbk = bucket_count(len(dirs)), bucket_count(len(files))
    dtab, ftab = [EMPTY] * dbk, [EMPTY] * fbk
    for d in dirs:
        parent_off = dirs[d["parent"]]["off"] if d["parent"] is not None else 0
        h = path_hash(parent_off, d["name"]) % dbk
        d["next_hash"] = dtab[h]
        dtab[h] = d["off"]
    for f in files:
        h = path_hash(dirs[f["parent"]]["off"], f["name"]) % fbk
        f["next_hash"] = ftab[h]
        ftab[h] = f["off"]

    dir_meta = bytearray(dir_meta_size)
    for d in dirs:
        parent_off = dirs[d["parent"]]["off"] if d["parent"] is not None else 0
        sibling = EMPTY
        if d["parent"] is not None:
            sibs = dirs[d["parent"]]["children"]
            k = sibs.index(dirs.index(d))
            sibling = dirs[sibs[k + 1]]["off"] if k + 1 < len(sibs) else EMPTY
        child = dirs[d["children"][0]]["off"] if d["children"] else EMPTY
        first = files[d["files"][0]]["off"] if d["files"] else EMPTY
        struct.pack_into("<6I", dir_meta, d["off"], parent_off, sibling, child, first, d["next_hash"], len(d["name"]))
        dir_meta[d["off"] + 0x18:d["off"] + 0x18 + len(d["name"])] = d["name"]
    file_meta = bytearray(file_meta_size)
    for f in files:
        sibs = dirs[f["parent"]]["files"]
        k = sibs.index(files.index(f))
        sibling = files[sibs[k + 1]]["off"] if k + 1 < len(sibs) else EMPTY
        struct.pack_into("<IIQQII", file_meta, f["off"], dirs[f["parent"]]["off"], sibling, f["data"], f["size"],
                         f["next_hash"], len(f["name"]))
        file_meta[f["off"] + 0x20:f["off"] + 0x20 + len(f["name"])] = f["name"]

    pos = align(DATA_OFFSET + data_size, 4)
    layout = []
    for blob in (struct.pack(f"<{dbk}I", *dtab), bytes(dir_meta), struct.pack(f"<{fbk}I", *ftab), bytes(file_meta)):
        layout.append((pos, len(blob), blob))
        pos = align(pos + len(blob), 4)
    header = struct.pack("<10Q", 0x50, layout[0][0], layout[0][1], layout[1][0], layout[1][1],
                         layout[2][0], layout[2][1], layout[3][0], layout[3][1], DATA_OFFSET)
    return header, files, layout, pos


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    header, files, layout, total = build(sys.argv[1])
    with open(sys.argv[2], "wb") as out:
        out.write(header.ljust(DATA_OFFSET, b"\0"))
        for f in files:
            out.seek(DATA_OFFSET + f["data"])
            with f["path"].open("rb") as src:
                while True:
                    b = src.read(1 << 22)
                    if not b:
                        break
                    out.write(b)
        for p, _n, blob in layout:
            out.seek(p)
            out.write(blob)
        out.truncate(total)
    print(f"{sys.argv[2]}: {len(files)} arquivos, {total} bytes")


if __name__ == "__main__":
    main()
