#!/bin/bash
set -eu
cd /mnt/d/Projetos/claude/gow-work
export LD_LIBRARY_PATH="$PWD/tools/root/usr/lib/x86_64-linux-gnu:$PWD/tools/root/usr/lib/arm-linux-gnueabihf"
tools/root/usr/bin/arm-linux-gnueabihf-objdump -Cd --start-address=0x9c154 --stop-address=0x9c2ac gow-original > provider-check.asm
tools/root/usr/bin/arm-linux-gnueabihf-objdump -Cd --start-address=0x2b500 --stop-address=0x2be3c gow-original > profile-check.asm
