#!/bin/bash
# gmloader-next (GPLv2): ELF loader for Android libraries, bionic->glibc bridges, fake JNI.
# Pinned to the commit this port was written against.
set -e
cd "$(dirname "$0")/.."
mkdir -p third_party
if [ ! -d third_party/gmloader-next/.git ]; then
  git clone https://github.com/PortsMaster/gmloader-next.git third_party/gmloader-next
fi
git -C third_party/gmloader-next fetch --depth 1 origin 2a9aa04 2>/dev/null || true
git -C third_party/gmloader-next checkout -q 2a9aa04 2>/dev/null || echo "note: could not pin 2a9aa04, using $(git -C third_party/gmloader-next rev-parse --short HEAD)"
# our changes to its ELF loader (R_AARCH64_TLSDESC)
for p in patches/gmloader-next-*.patch; do
  [ -f "$p" ] || continue
  git -C third_party/gmloader-next apply --check "../../$p" 2>/dev/null && git -C third_party/gmloader-next apply "../../$p" && echo "applied $p"
done
