"""Disable the film-grain effect in the locally converted Graveyard Keeper 1.405 APK."""
import hashlib
import os
from pathlib import Path
import shutil
import struct
import sys
import tempfile
import zipfile
import zlib


def disable_grain(path):
    name = "assets/bin/Data/Managed/Assembly-CSharp.dll"
    with zipfile.ZipFile(path) as archive:
        info = archive.getinfo(name)
        data = bytearray(archive.read(info))
        directory = archive.start_dir
    if hashlib.sha256(data).hexdigest() != "26f7f38832263c5b1cdcc6c42464980b00a099baa41164f583726976a3220ba5":
        raise ValueError("Expected the verified Mono assembly from GOG 1.405")
    if info.compress_type != zipfile.ZIP_STORED or info.flag_bits & 8:
        raise ValueError("Expected stored assembly with CRC in local header")

    # GameSettings.Init: tiny header, IL_0026 ldc.i4.1 before Behaviour.set_enabled.
    pe = struct.unpack_from("<I", data, 0x3c)[0]
    section_count = struct.unpack_from("<H", data, pe + 6)[0]
    optional_size = struct.unpack_from("<H", data, pe + 20)[0]
    for index in range(section_count):
        section = pe + 24 + optional_size + index * 40
        _, address, size, raw = struct.unpack_from("<4I", data, section + 8)
        if address <= 0x90cf9 < address + size:
            offset = raw + 0x90cf9 - address + 1 + 0x26
            break
    else:
        raise ValueError("Unexpected PE sections")
    if data[offset:offset+2] != bytes((0x17, 0x6f)):
        raise ValueError("Unexpected IL in GameSettings.Init")
    data[offset] = 0x16
    crc = struct.pack("<I", zlib.crc32(data))
    backup = path.with_suffix(".pre-grain.apk.bak")
    if not backup.exists():
        shutil.copy2(path, backup)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as temp:
        staged = Path(temp.name)
    try:
        shutil.copy2(path, staged)
        with staged.open("r+b") as out:
            out.seek(info.header_offset + 26)
            namesize, extra = struct.unpack("<HH", out.read(4))
            out.seek(info.header_offset + 30 + namesize + extra + offset)
            out.write(data[offset:offset+1])
            out.seek(info.header_offset + 14)
            out.write(crc)
            out.seek(directory)
            while True:
                start = out.tell()
                header = out.read(46)
                if header[:4] != b"PK\x01\x02":
                    raise ValueError("Assembly missing from central directory")
                n, x, c = struct.unpack_from("<HHH", header, 28)
                if out.read(n) == name.encode():
                    out.seek(start + 16)
                    out.write(crc)
                    break
                out.seek(x + c, 1)
        with zipfile.ZipFile(staged) as archive:
            if archive.read(name) != data or archive.testzip():
                raise ValueError("Patched archive failed verification")
        os.replace(staged, path)
    finally:
        if staged.exists():
            staged.unlink()


if __name__ == "__main__":
    disable_grain(Path(sys.argv[1]))
