#!/bin/bash
# wsl-disasm.sh <libil2cpp.so> <inicio_hex> <fim_hex>: desmonta trecho ARM64
OD=$(command -v llvm-objdump || ls /usr/bin/llvm-objdump-* 2>/dev/null | head -1 || command -v aarch64-linux-gnu-objdump)
[ -z "$OD" ] && OD=aarch64-linux-gnu-objdump
$OD -d --no-show-raw-insn --start-address=$2 --stop-address=$3 "$1" | tail -n +7
