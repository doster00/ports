#!/usr/bin/env python3
"""EA 'LOCH/LOCL' locale files: a 20-byte LOCH header, then LOCL = magic, size, 0, count,
count offsets (from the start of LOCL), UTF-16LE NUL-terminated strings. Index-based: string i
means the same thing in every language."""
import struct


def read(data):
    assert data[:4] == b'LOCH' and data[20:24] == b'LOCL', 'not a LOCH/LOCL file'
    size, zero, count = struct.unpack_from('<3I', data, 24)
    offs = struct.unpack_from('<%dI' % count, data, 36)
    out = []
    for o in offs:
        p = 20 + o
        e = p
        while data[e:e + 2] != b'\0\0':
            e += 2
        out.append(data[p:e].decode('utf-16-le'))
    return data[:20], out


def write(header, strings):
    count = len(strings)
    blob = bytearray()
    offs = []
    base = 16 + 4 * count
    for s in strings:
        offs.append(base + len(blob))
        blob += s.encode('utf-16-le') + b'\0\0\0\0'  # the originals leave a 2-byte gap after the NUL
    body = struct.pack('<3I', base + len(blob), 0, count) + struct.pack('<%dI' % count, *offs) + bytes(blob)
    return header + b'LOCL' + body
