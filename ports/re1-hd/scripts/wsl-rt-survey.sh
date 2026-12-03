#!/bin/bash
cd ~/re1-hd-work/RE1-Remake-Recomp
echo "== runtime win32"; wc -c framework/win32/runtime/* | sort -n | tail -40
echo "== apple-isms em .c/.h"; grep -l -E "__APPLE__|mach/|CoreFoundation|os_unfair|dispatch_|mach_absolute" framework/win32/runtime/*.c framework/win32/runtime/*.h framework/runtime/*.c 2>/dev/null
echo "== src"; find src -type f | xargs wc -c | sort -n | tail -30
echo "== docs"; ls docs; 
echo "== rt32 memory layout"; grep -n -i -E "mmap|0x140000000|guest base|GUEST|MAP_FIXED" framework/win32/runtime/rt32.c | head -30
