#!/bin/bash
cd ~/rush-rally-origins-work/gamedata/lib/arm64-v8a
[ -s /tmp/rr-dis.txt ] || aarch64-linux-gnu-objdump -d --no-show-raw-insn libRushRallyRemastered.so 2>/dev/null > /tmp/rr-dis.txt
grep -n -E "str\s+s[0-9]+, \[x[0-9]+, #452\]" /tmp/rr-dis.txt | head -20
