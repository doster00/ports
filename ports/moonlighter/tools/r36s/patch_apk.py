import hashlib
import shutil
import struct
import sys
import zipfile
import zlib
from pathlib import Path

ENTRY = "assets/bin/Data/Managed/Assembly-CSharp.dll"
EXPECTED = "f7066154e4b0f99d1cbe234e4ad977a35cff998fddb233090f14a9898fe4f6bb"

source, replacement, output = map(Path, sys.argv[1:])
with zipfile.ZipFile(source) as archive:
    entry = archive.getinfo(ENTRY)
    if entry.compress_type != zipfile.ZIP_STORED or entry.flag_bits & 9:
        raise ValueError("Expected an unencrypted, stored entry with fixed headers")
    if hashlib.sha256(archive.read(entry)).hexdigest() != EXPECTED:
        raise ValueError("Unexpected original assembly")
    entries = archive.infolist()
    central_start = archive.start_dir

new_data = replacement.read_bytes()
if not new_data.startswith(b"MZ") or len(new_data) > entry.file_size:
    raise ValueError("Replacement exceeds the stored assembly's size or is invalid")
new_data = new_data.ljust(entry.file_size, b"\0")
checksum = struct.pack("<I", zlib.crc32(new_data))
with output.open("xb") as raw, source.open("rb") as original:
    shutil.copyfileobj(original, raw, length=4 * 1024 * 1024)

with output.open("r+b") as raw:
    raw.seek(entry.header_offset)
    header = raw.read(30)
    if not header.startswith(b"PK\x03\x04"):
        raise ValueError("Invalid local header")
    name_size, extra_size = struct.unpack_from("<HH", header, 26)
    raw.seek(entry.header_offset + 14)
    raw.write(checksum)
    raw.seek(entry.header_offset + 30 + name_size + extra_size)
    raw.write(new_data)

    offset = central_start
    for item in entries:
        raw.seek(offset)
        header = raw.read(46)
        if not header.startswith(b"PK\x01\x02"):
            raise ValueError("Invalid central header")
        if item.filename == ENTRY:
            raw.seek(offset + 16)
            raw.write(checksum)
            break
        offset += 46 + sum(struct.unpack_from("<HHH", header, 28))
    else:
        raise ValueError("Assembly entry missing from central directory")

with zipfile.ZipFile(output) as archive:
    if archive.read(ENTRY) != new_data or archive.getinfo(ENTRY).header_offset != entry.header_offset:
        raise ValueError("Modified APK did not verify")
print(output, flush=True)

