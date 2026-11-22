#!/usr/bin/env python3
"""Finds uncompressed LOCH (locale) files inside the EB archive (the OBB) and reports them."""
import struct
import sys

path = sys.argv[1]
magic = b'LOCH\x14\x00\x00\x00'
hits = []
with open(path, 'rb') as f:
    pos = 0
    tail = b''
    while True:
        block = f.read(8 << 20)
        if not block:
            break
        data = tail + block
        i = data.find(magic)
        while i >= 0:
            hits.append(pos - len(tail) + i)
            i = data.find(magic, i + 1)
        tail = data[-7:]
        pos += len(block)
    for h in hits:
        f.seek(h)
        head = f.read(64)
        size = struct.unpack_from('<I', head, 24)[0]
        f.seek(h)
        body = f.read(min(size + 20, 4 << 20))
        text = body.decode('utf-16-le', errors='ignore')
        tag = [w for w in ('Jogar', 'Jugar', 'Play', 'Spielen', 'Jouer', 'Gioca') if w in text]
        print(h, 'LOCL size', size, tag[:3])
print(len(hits), 'arquivos LOCH')
