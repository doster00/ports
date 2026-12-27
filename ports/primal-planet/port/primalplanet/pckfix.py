#!/usr/bin/env python3
"""Primal Planet (Switch) project.pck: texturas importadas só como S3TC ("path.s3tc=") não carregam em GPU sem S3TC
(Mali): o Godot não acha caminho para o recurso ("No loader found ... CompressedTexture2D"). Este script troca, no próprio
pck e sem mudar tamanho, a linha "path.s3tc=" por "path=" (e acrescenta ";pad" no fim para manter o tamanho). Assim o
Godot carrega o .ctex e, sem S3TC na GPU, descomprime na CPU. Guarda os bytes originais em <pck>.pckfix.json.
Uso: pckfix.py <project.pck> [--check|--revert]. Port: doster00. Não distribui nada do jogo.
"""
import json, os, struct, sys

def entries(f):
    f.seek(0); h = f.read(0x60)
    if h[:4] != b"GDPC": raise SystemExit("não é um pck do Godot")
    ver, flags, base = struct.unpack_from("<I", h, 4)[0], struct.unpack_from("<I", h, 20)[0], struct.unpack_from("<Q", h, 24)[0]
    if ver != 2 or flags & 1: raise SystemExit("formato de pck não suportado (versão %d, flags %#x)" % (ver, flags))
    n = struct.unpack("<I", f.read(4))[0]
    for _ in range(n):
        l = struct.unpack("<I", f.read(4))[0]; name = f.read(l).rstrip(b"\0").decode()
        off, size = struct.unpack("<QQ", f.read(16)); f.read(20)
        yield name, base + off, size

def main():
    pck = sys.argv[1]; mode = sys.argv[2] if len(sys.argv) > 2 else "--apply"
    bak = pck + ".pckfix.json"
    with open(pck, "r+b") as f:
        if mode == "--revert":
            data = json.load(open(bak))
            for off, hexd in data.items():
                f.seek(int(off)); f.write(bytes.fromhex(hexd))
            os.remove(bak); print("pckfix: revertido (%d arquivos)" % len(data)); return
        todo = []
        for name, off, size in list(entries(f)):
            if not name.endswith(".import"): continue
            f.seek(off); d = f.read(size)
            if b"\npath.s3tc=" in d and b"\npath=" not in d:
                new = d.replace(b"\npath.s3tc=", b"\npath=", 1)
                new = new + b";pad\n" if new.endswith(b"\n") else new + b"\n;pad"
                assert len(new) == len(d)
                todo.append((off, d, new))
        if mode == "--check":
            print("pckfix: %d texturas só-S3TC a corrigir" % len(todo)); sys.exit(1 if todo else 0)
        if not todo:
            print("pckfix: nada a fazer"); return
        old = json.load(open(bak)) if os.path.exists(bak) else {}
        for off, d, _ in todo: old.setdefault(str(off), d.hex())
        with open(bak + ".tmp", "w") as b: json.dump(old, b)
        os.replace(bak + ".tmp", bak)
        for off, _, new in todo:
            f.seek(off); f.write(new)
        f.flush(); os.fsync(f.fileno())
        print("pckfix: %d texturas só-S3TC passam a carregar pelo caminho genérico" % len(todo))

main()
