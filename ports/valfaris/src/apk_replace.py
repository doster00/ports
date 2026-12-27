#!/usr/bin/env python3
"""apk_replace.py: rewrite a pmunity APK (stored entries, data 4-byte aligned) with some entries replaced.

Usage: apk_replace.py <in.apk> <out.apk> <entry>=<file> [<entry>=<file> ...]
Every entry is copied stored, in the same order, its data aligned to 4 bytes (zipalign's 0xD935 extra field),
streamed (no entry is held whole in memory). Runs on the handheld (python3) so the APK never crosses the network.
"""
import os
import shutil
import struct
import sys
import zipfile
import zlib


def crc_of(path):
    c = 0
    with open(path, "rb") as f:
        while True:
            b = f.read(1 << 20)
            if not b:
                return c & 0xFFFFFFFF
            c = zlib.crc32(b, c)


def main():
    src, dst = sys.argv[1], sys.argv[2]
    repl = dict(a.split("=", 1) for a in sys.argv[3:])
    zin = zipfile.ZipFile(src)
    names = {i.filename for i in zin.infolist()}
    for k in repl:
        if k not in names:
            sys.exit("entry not in the APK: " + k)
    zout = zipfile.ZipFile(dst, "w", zipfile.ZIP_STORED, allowZip64=False)
    for i in zin.infolist():
        if i.compress_type != zipfile.ZIP_STORED:
            sys.exit("compressed entry (not a pmunity APK?): " + i.filename)
        o = zipfile.ZipInfo(i.filename, i.date_time)
        o.compress_type = zipfile.ZIP_STORED
        o.external_attr = i.external_attr
        o.create_system = i.create_system
        name_len = len(i.filename.encode("utf-8"))
        off = zout.fp.tell()
        pad = 4 + ((-(off + 30 + name_len + 4)) % 4)
        o.extra = struct.pack("<HH", 0xD935, pad - 4) + b"\0" * (pad - 4)
        if i.filename in repl:
            path = repl[i.filename]
            o.file_size = os.path.getsize(path)
            o.CRC = crc_of(path)
            with open(path, "rb") as f, zout.open(o, "w") as w:
                shutil.copyfileobj(f, w, 1 << 20)
            print("replaced", i.filename, i.file_size, "->", o.file_size)
        else:
            o.file_size = i.file_size
            with zin.open(i) as r, zout.open(o, "w") as w:
                shutil.copyfileobj(r, w, 1 << 20)
    zout.close()
    # check: every entry stored, data aligned, the replaced ones' CRC
    z = zipfile.ZipFile(dst)
    with open(dst, "rb") as f:
        for i in z.infolist():
            f.seek(i.header_offset)
            h = f.read(30)
            n, e = struct.unpack("<HH", h[26:30])
            if (i.header_offset + 30 + n + e) % 4:
                sys.exit("misaligned: " + i.filename)
    bad = z.testzip()
    if bad:
        sys.exit("bad CRC: " + bad)
    print("ok", len(z.infolist()), "entries")


if __name__ == "__main__":
    main()
