#!/bin/bash
find "$HOME" -maxdepth 4 -type d \( -iname '*nextos*' -o -iname '*AI-Port*' \) 2>/dev/null
command -v aarch64-linux-gnu-objdump
command -v llvm-objdump
