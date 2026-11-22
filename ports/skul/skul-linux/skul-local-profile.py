#!/usr/bin/env python3
"""Select the built-in local profile in the Skul 1.9.1 pmunity test build."""

import argparse
import hashlib
from pathlib import Path
import struct
import zipfile
import zlib


PLATFORMS = "assets/bin/Data/Managed/Platforms.dll"
ORIGINAL_HASH = "8f5274d1bf0a4af4082ca6b25ec63f51b4f0d78638dcdd252608792dcb340f38"
# IL in the exact Platforms.dll identified above, checked with Mono.Cecil.
DLC_GETTER = bytes.fromhex(
    "02283C0000060A06450300000002000000090000000B0000002B0B027B120000042A172A162A162A"
)
PATCHES = (
    # PlatformManager.Initialize: construct the local profile that writes editor.dat.
    (0x809, bytes.fromhex("732000000A"), bytes.fromhex("735E000006")),
    # The compiler shares one getter for cheats and the DLC purchase menu.
    (0xB1B, bytes.fromhex("172A"), bytes.fromhex("162A")),
    # The development DLC implementation defaults to ForceActivate.
    (0xAB8, DLC_GETTER, b"\x16" + b"\x00" * (len(DLC_GETTER) - 2) + b"\x2a"),
)


def update_assembly(original):
    if hashlib.sha256(original).hexdigest() != ORIGINAL_HASH:
        raise ValueError("Unsupported Platforms.dll. Use the original Skul 1.9.1 test build.")
    patched = bytearray(original)
    for offset, before, after in PATCHES:
        if len(before) != len(after) or patched[offset:offset + len(before)] != before:
            raise ValueError(f"Unexpected method body at {offset:#x}")
        patched[offset:offset + len(before)] = after
    return patched


def central_crc_offset(stream, start):
    stream.seek(start)
    while True:
        offset = stream.tell()
        header = stream.read(46)
        if header[:4] != b"PK\x01\x02":
            raise ValueError("Platforms.dll missing from the central directory")
        name_size, extra_size, comment_size = struct.unpack_from("<3H", header, 28)
        if stream.read(name_size) == PLATFORMS.encode():
            return offset + 16
        stream.seek(extra_size + comment_size, 1)


def patch_apk(path):
    with zipfile.ZipFile(path) as archive:
        info = archive.getinfo(PLATFORMS)
        if info.compress_type != zipfile.ZIP_STORED or info.flag_bits & 8:
            raise ValueError("Expected the aligned, uncompressed pmunity APK")
        original = archive.read(info)
        patched = update_assembly(original)
        central = archive.start_dir

    crc = struct.pack("<I", zlib.crc32(patched))
    with path.open("r+b") as stream:
        central_crc = central_crc_offset(stream, central)
        stream.seek(info.header_offset + 26)
        name_size, extra_size = struct.unpack("<2H", stream.read(4))
        stream.seek(info.header_offset + 30 + name_size + extra_size)
        stream.write(patched)
        stream.seek(info.header_offset + 14)
        stream.write(crc)
        stream.seek(central_crc)
        stream.write(crc)

    with zipfile.ZipFile(path) as archive:
        if archive.read(PLATFORMS) != patched:
            raise ValueError("Could not verify patched APK entry")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("apk", type=Path, help="a writable copy of the pmunity test APK")
    args = parser.parse_args()
    patch_apk(args.apk)
    print("Local profile applied. Gameplay cheats and DLC are disabled.")
