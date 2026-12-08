#!/usr/bin/env python3
"""Símbolos dinâmicos de um módulo NSO já descomprimido (gamedata/nso/<mod>.{text,rodata,data,json}).
Uso: nsosyms.py <dir_nso> <mod> [filtro]  -> imprime "valor tamanho tipo bind nome" (valor relativo ao módulo).
Também importável: load_image(), dynsyms()."""
import json, struct, sys
from pathlib import Path


def load_image(nso_dir, mod):
    nso_dir = Path(nso_dir)
    info = json.loads((nso_dir / f"{mod}.json").read_text())
    segs = info["segments"]
    end = segs["data"]["mem_offset"] + segs["data"]["size"]
    img = bytearray(end)
    for name in ("text", "rodata", "data"):
        b = (nso_dir / f"{mod}.{name}").read_bytes()
        off = segs[name]["mem_offset"]
        img[off:off + len(b)] = b
    return bytes(img), info


def dynamic(img):
    mod0 = struct.unpack_from("<I", img, 4)[0]
    assert img[mod0:mod0 + 4] == b"MOD0", "sem MOD0"
    dyn_off = mod0 + struct.unpack_from("<i", img, mod0 + 4)[0]
    tags = {}
    i = dyn_off
    while True:
        tag, val = struct.unpack_from("<qQ", img, i)
        i += 16
        if tag == 0:
            break
        tags.setdefault(tag, []).append(val)
    return tags


def dynsyms(img):
    t = dynamic(img)
    symtab, strtab = t[6][0], t[5][0]
    # número de símbolos: pelo DT_HASH (4) ou DT_GNU_HASH; aqui pelo nchain do DT_HASH quando existe
    if 4 in t:
        nsyms = struct.unpack_from("<I", img, t[4][0] + 4)[0]
    else:
        nsyms = (strtab - symtab) // 24 if strtab > symtab else 0
    out = []
    for k in range(nsyms):
        name, info, other, shndx, value, size = struct.unpack_from("<IBBHQQ", img, symtab + k * 24)
        s = img[strtab + name:img.index(b"\0", strtab + name)].decode("ascii", "replace")
        out.append({"name": s, "value": value, "size": size, "type": info & 15, "bind": info >> 4, "shndx": shndx})
    return out


if __name__ == "__main__":
    img, _ = load_image(sys.argv[1], sys.argv[2])
    flt = sys.argv[3] if len(sys.argv) > 3 else ""
    for s in dynsyms(img):
        if flt in s["name"]:
            print(f"{s['value']:#010x} {s['size']:6d} t{s['type']} b{s['bind']} sh{s['shndx']} {s['name']}")
