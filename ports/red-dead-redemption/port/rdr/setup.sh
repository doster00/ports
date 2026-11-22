#!/bin/bash
# Prepares the port from the player's rdr.apks (in gamedata/). Read-only on that file: the game's data
# stays inside it and rdloader reads it from there.
#   lib/librdr.so, lib/libc++_shared.so   extracted from base.apk
#   assets.idx                            where every asset sits inside the .apks (byte ranges)
#   assets-x.bin                          the few compressed assets, unpacked (a few MB)
# Exit codes: 0 ok, 1 no/invalid .apks, 2 no space.
set -e
cd "$(dirname "$0")"
APKS="${1:-$(ls -1 gamedata/*.apks 2>/dev/null | head -n1)}"
[ -f "$APKS" ] || { echo "Nenhum .apks em $(pwd)/gamedata: coloque o rdr.apks la."; exit 1; }
FREE=$(df -Pk . | awk 'NR==2 {print $4}')
[ "${FREE:-0}" -gt 204800 ] || { echo "Pouco espaco livre no cartao (precisa de ~200 MB)."; exit 2; }
echo "APKS: $APKS"
python3 - "$APKS" <<'PY'
import os, struct, sys, zipfile

apks_path = os.path.abspath(sys.argv[1])
f = open(apks_path, "rb")
outer = zipfile.ZipFile(f)

def data_start(base, hoff):
    """offset of an entry's data: its local header is at base + hoff"""
    f.seek(base + hoff)
    h = f.read(30)
    if h[:4] != b"PK\x03\x04": raise SystemExit("bad local header at %d" % (base + hoff))
    n, e = struct.unpack("<HH", h[26:30])
    return base + hoff + 30 + n + e

apks = [i for i in outer.infolist() if i.filename.endswith(".apk")]
if "base.apk" not in [i.filename for i in apks]: raise SystemExit("este .apks nao tem base.apk")
for i in apks:
    if i.compress_type != zipfile.ZIP_STORED: raise SystemExit(i.filename + " esta comprimido dentro do .apks")
# base.apk first, then the asset packs in name order: the first one to name an asset wins
apks.sort(key=lambda i: (i.filename != "base.apk", i.filename))

os.makedirs("lib", exist_ok=True)
idx = open("assets.idx.part", "w")
idx.write("@%s\n@%s\n" % (apks_path, os.path.abspath("assets-x.bin")))
xbin = open("assets-x.bin.part", "wb")
seen = set(); stored = packed = 0; stored_bytes = 0
def copy(src, dst):
    while True:
        b = src.read(1 << 20)
        if not b: break
        dst.write(b)
for a in apks:
    base = data_start(0, a.header_offset)
    inner = zipfile.ZipFile(outer.open(a))
    for e in inner.infolist():
        if a.filename == "base.apk" and e.filename in ("lib/arm64-v8a/librdr.so", "lib/arm64-v8a/libc++_shared.so"):
            out = "lib/" + os.path.basename(e.filename)
            with inner.open(e) as s, open(out + ".part", "wb") as d: copy(s, d)
            os.replace(out + ".part", out)
            print("extraido:", out, e.file_size)
            continue
        if not e.filename.startswith("assets/") or e.filename.endswith("/"): continue
        name = e.filename[len("assets/"):]
        if name in seen: continue
        seen.add(name)
        if e.compress_type == zipfile.ZIP_STORED:
            idx.write("0\t%d\t%d\t%s\n" % (data_start(base, e.header_offset), e.file_size, name))
            stored += 1; stored_bytes += e.file_size
        else:
            off = xbin.tell()
            with inner.open(e) as s: copy(s, xbin)
            idx.write("1\t%d\t%d\t%s\n" % (off, e.file_size, name))
            packed += 1
    print("%s: ok" % a.filename)
idx.close(); xbin.close()
for n in ("lib/librdr.so", "lib/libc++_shared.so"):
    if not os.path.exists(n): raise SystemExit("base.apk sem " + n)
os.replace("assets-x.bin.part", "assets-x.bin")
os.replace("assets.idx.part", "assets.idx")
print("assets: %d lidos direto do .apks (%.1f GB), %d descompactados" % (stored, stored_bytes / 2**30, packed))
PY
mkdir -p files
echo "$(stat -c %s "$APKS") $(basename "$APKS")" > .setup-ok
echo "Pronto."
