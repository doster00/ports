#!/bin/bash
# Unpacks what wdloader needs from the APK in this folder (or the one given as $1):
#   lib/libwelldweller_loader.so, lib/libwelldweller_game.so, romfs/ (assets/romfs of the APK)
# Read-only on the APK. Needs python3 (the image has it). About 700 MB on disk.
set -e
cd "$(dirname "$0")"
APK="${1:-$(ls -1 *.apk 2>/dev/null | head -n1)}"
[ -f "$APK" ] || { echo "no APK here: put the Well Dweller APK in $(pwd)"; exit 1; }
echo "APK: $APK"
python3 - "$APK" <<'PY'
import sys, zipfile, os, shutil
apk = zipfile.ZipFile(sys.argv[1])
names = apk.namelist()
need = ["lib/arm64-v8a/libwelldweller_loader.so", "lib/arm64-v8a/libwelldweller_game.so"]
for n in need:
    if n not in names: sys.exit("APK has no " + n)
os.makedirs("lib", exist_ok=True)
for n in need:
    with apk.open(n) as s, open("lib/" + os.path.basename(n), "wb") as d: shutil.copyfileobj(s, d, 1 << 20)
romfs = [n for n in names if n.startswith("assets/romfs/") and not n.endswith("/")]
if not romfs: sys.exit("APK has no assets/romfs")
for n in romfs:
    out = os.path.join("romfs", n[len("assets/romfs/"):])
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with apk.open(n) as s, open(out, "wb") as d: shutil.copyfileobj(s, d, 1 << 20)
print("ok: %d romfs files" % len(romfs))
PY
mkdir -p saves
