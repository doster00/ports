#!/bin/bash
L=/mnt/d/Projetos/ports/rush-rally-origins/build/r36s-libs/libmali-g31.so
aarch64-linux-gnu-objdump -d --no-show-raw-insn --start-address=0x550b60 --stop-address=0x550c20 $L 2>/dev/null | tail -n +7
echo ---
aarch64-linux-gnu-nm -D --defined-only $L | grep -i -E "blob|cache" | head -20
