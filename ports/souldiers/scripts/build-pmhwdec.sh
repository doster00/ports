#!/bin/bash
# WSL: libpmhwdec (Knifethrower, LGPL-2.1+) + pmhwdec-test + Rockchip MPP (Apache-2.0) só armhf, para o ua_host do Souldiers.
# Deriva de ~/gk/pmu-armhf/tools/pmhwdec/build.sh sem as partes arm64/aarch64 (o R36S usa o ua_host armv7).
# Saída: ~/gk/pmhwdec-out/armhf/{libpmhwdec.so.1,pmhwdec-test,librockchip_mpp.so,LICENSE.mpp.txt}
set -euo pipefail
S=~/gk/pmu-armhf/tools/pmhwdec/build.sh
T=$(mktemp)
# tira os docker run das arquiteturas arm64/aarch64 (cada um ocupa 2 linhas) e a listagem final que as cita
awk '
  /docker run --rm --platform linux\/arm64/ && !inmpp { skip=1 }
  /MPP_ARM64:-0}" = 1 \]; then/ { inmpp=1 }
  inmpp && /^fi$/ { inmpp=0; next }
  inmpp { next }
  skip { if ($0 ~ /\|\| true$/) skip=0; next }
  /^ls -l / { print "ls -l \"$OUT\"/armhf/"; next }
  /^  \$\(\[/ { next }
  { print }
' "$S" > "$T"
grep -n "docker run" "$T"
bash "$T" ~/gk/pmhwdec-out
rm -f "$T"
cp -r ~/gk/pmhwdec-out/src/pmhwdec/COPYING* ~/gk/pmhwdec-out/armhf/ 2>/dev/null || cp ~/gk/pmhwdec-out/src/pmhwdec/LICENSE* ~/gk/pmhwdec-out/armhf/ 2>/dev/null || true
git -C ~/gk/pmhwdec-out/src/pmhwdec rev-parse --short HEAD
ls -la ~/gk/pmhwdec-out/armhf
