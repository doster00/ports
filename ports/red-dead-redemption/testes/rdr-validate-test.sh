#!/bin/bash
set -eu
OUT=$(mktemp -d /home/ark/rdr-diag-XXXXXX)
cd /home/ark/rd-build
cp port/rdr/rdloader "$OUT/rdloader-before"
make -j2 > "$OUT/build.log" 2>&1 || { tail -50 "$OUT/build.log"; exit 1; }
if pgrep -x rdloader >/dev/null || pgrep -x retroarch >/dev/null; then echo 'Device busy'; exit 2; fi
cp /roms/ports/rdr/rd.cfg "$OUT/test.cfg"
printf '\nres_scale=1.0\n' >> "$OUT/test.cfg"
trap 'sudo systemctl start emulationstation' EXIT
sudo systemctl stop emulationstation
cd /roms/ports/rdr
set +e
SDL_GAMECONTROLLERCONFIG_FILE=/opt/inttools/gamecontrollerdb.txt env VK_LAYER_PATH=/home/ark/rdr-validation/root/usr/share/vulkan/explicit_layer.d VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation LD_LIBRARY_PATH=/home/ark/rdr-validation/root/usr/lib/aarch64-linux-gnu timeout -k 3 20 /home/ark/rd-build/port/rdr/rdloader -c "$OUT/test.cfg" > "$OUT/test.log" 2>&1
RC=$?
set -e
printf 'result=%s output=%s\n' "$RC" "$OUT"
grep -E 'Validation|VUID|ERROR|error|failed' "$OUT/test.log" | tail -65
sudo systemctl start emulationstation
systemctl is-active emulationstation
