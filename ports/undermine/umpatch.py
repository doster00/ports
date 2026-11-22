#!/usr/bin/env python3
"""UnderMine 1.2.1.16: let the game load without Steam (python3, standard library only).

Thor.Game.LoadCoroutine sets sServerTimeUTC from SteamUtils.GetServerRealTime() without checking
SteamManager.Initialized; without Steam that throws "Steamworks is not initialized", the load
coroutine dies and the game stays on its loading screen. The statement is turned into NOPs (the
field already holds DateTime.UtcNow from the class's static constructor; it only times the WHIP
cycle). TitleEncounter.OnGUI's "Unable to initialize Steam!" label is skipped.

Byte patterns, not offsets or tokens, so it also works on the assembly asmpatch rewrote inside the
APK. Same size; already patched: nothing to do.
Usage: umpatch.py <UnderMine.dll | UnderMine.apk>
"""
import re
import struct
import sys
import zipfile
import zlib

ENTRY = "assets/bin/Data/Managed/UnderMine.dll"
# call GetServerRealTime; conv.u8; call FromUnixTimeSeconds; stloc.2; ldloca.s 2;
# call get_UtcDateTime; stsfld sServerTimeUTC  (24 bytes, no net stack change)
LOAD = re.compile(rb"\x28...\x0a\x6e\x28...\x0a\x0c\x12\x02\x28...\x0a\x80...\x04", re.S)
LOAD_DONE = b"\x00" * 24
# OnGUI: call Application.get_isPlaying; brfalse <far>; call SteamManager.get_Initialized; brtrue.s
GUI = re.compile(rb"(\x28...\x0a\x39\x84\x00\x00\x00)\x28...\x0a(\x2d\x7d\x12\x00\x22)", re.S)
GUI_DONE = re.compile(rb"\x28...\x0a\x39\x84\x00\x00\x00\x17\x00\x00\x00\x00\x2d\x7d\x12\x00\x22", re.S)


def patch(data):
    data = bytearray(data)
    done = []
    m = list(LOAD.finditer(data))
    if len(m) == 1:
        data[m[0].start():m[0].end()] = LOAD_DONE
        done.append("LoadCoroutine: Steam server time call removed")
    elif not m:
        done.append("LoadCoroutine: pattern not found (already patched?)")
    else:
        raise SystemExit("umpatch: LoadCoroutine pattern found %d times, not patching" % len(m))
    m = list(GUI.finditer(data))
    if len(m) == 1:
        s = m[0].start(1) + len(m[0].group(1))
        data[s:s + 5] = b"\x17\x00\x00\x00\x00"
        done.append("TitleEncounter.OnGUI: Steam warning skipped")
    elif GUI_DONE.search(data):
        done.append("TitleEncounter.OnGUI: already patched")
    else:
        done.append("TitleEncounter.OnGUI: pattern not found, left as is")
    return bytes(data), done


def patch_apk(path):
    with zipfile.ZipFile(path) as z:
        info = z.getinfo(ENTRY)
        data = z.read(info)
        cdir = z.start_dir
    if info.compress_type != zipfile.ZIP_STORED:
        raise SystemExit("umpatch: %s is compressed in the APK" % ENTRY)
    new, done = patch(data)
    if new == data:
        return done
    crc = struct.pack("<I", zlib.crc32(new))
    with open(path, "r+b") as f:
        f.seek(info.header_offset + 26)
        n, x = struct.unpack("<HH", f.read(4))
        f.seek(info.header_offset + 30 + n + x)
        f.write(new)
        f.seek(info.header_offset + 14)
        f.write(crc)
        f.seek(cdir)
        while True:
            h = f.read(46)
            if h[:4] != b"PK\x01\x02":
                raise SystemExit("umpatch: %s not in the central directory" % ENTRY)
            n, x, c = struct.unpack_from("<HHH", h, 28)
            name = f.read(n).decode()
            if name == ENTRY:
                f.seek(-(n + 46) + 16, 1)
                f.write(crc)
                break
            f.seek(x + c, 1)
    return done


def main():
    path = sys.argv[1]
    if path.lower().endswith(".apk"):
        done = patch_apk(path)
    else:
        data = open(path, "rb").read()
        new, done = patch(data)
        if new != data:
            open(path, "wb").write(new)
    for d in done:
        print("umpatch:", d)


if __name__ == "__main__":
    main()
