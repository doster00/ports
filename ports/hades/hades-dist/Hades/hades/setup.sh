#!/bin/bash
# Unpacks lib/libhades.so from the APK in this folder (or the one given as $1). Read-only on the APK:
# the game's assets stay inside it and are read from there.
set -e
cd "$(dirname "$0")"
APK="${1:-$(ls -1 *.apk 2>/dev/null | head -n1)}"
[ -f "$APK" ] || { echo "no APK here: put the Hades APK in $(pwd)"; exit 1; }
# the card is exFAT (no symlinks): point hd.cfg at the APK's own name
sed -i "s|^apk=.*|apk=$APK|" hd.cfg
echo "APK: $APK"
python3 - "$APK" <<'PY'
import sys, zipfile, os, shutil
apk = zipfile.ZipFile(sys.argv[1])
n = "lib/arm64-v8a/libhades.so"
if n not in apk.namelist(): sys.exit("APK has no " + n)
os.makedirs("lib", exist_ok=True)
with apk.open(n) as s, open("lib/libhades.so", "wb") as d: shutil.copyfileobj(s, d, 1 << 20)
print("ok")
PY
mkdir -p files
