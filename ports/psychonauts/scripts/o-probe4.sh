#!/bin/bash
cd ~/work/psychonauts-nx
find / -xdev -name "*.gcda" 2>/dev/null | head -3; find ~ -name "*.gcda" 2>/dev/null | wc -l
ls manifests/profiles/ | head; ls build/runs 2>/dev/null | head
aarch64-linux-gnu-gcc -print-file-name=libgcov.a
aarch64-linux-gnu-readelf -lW build/linux/v12/psychonauts.aarch64 | grep -E 'TLS|LOAD'
grep -n "PGO\|gcov" runtime/switch/switch_main.c | head -20
grep -n "PGO\|gcov" runtime/linux/linux_main.c | head
grep -n "O2\|-O0\|setjmp_frames\|optimizations" tools/pipeline/regenerate_game.py | head -30
