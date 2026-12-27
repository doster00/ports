#!/bin/bash
cd ~/work/psychonauts-nx
G=aarch64-linux-gnu-gcc
$G -v 2>&1 | grep -o -- '--enable-[a-z-]*\(=[a-z,-]*\)\?' | tr '\n' ' '; echo
echo 'int f(char*p){char b[64];__builtin_strcpy(b,p);return b[3];}' > /tmp/t.c
$G -O2 -S -o - /tmp/t.c | grep -E 'paciasp|bti|stack_chk|hint' | head
echo | $G -O2 -dM -E - | grep -E 'FORTIFY|PIE|PIC|__ARM_FEATURE_PAC|BTI' 
$G -O2 -Q --help=common 2>/dev/null | grep -E 'stack-protector|stack-clash|fPIE|fpie |fpic|plt|semantic-interposition' | head -20
B=build/linux/v11/psychonauts.aarch64
aarch64-linux-gnu-objdump -d $B --no-show-raw-insn | awk '{print $2}' | sort | uniq -c | sort -rn | head -40 > /tmp/ops.txt; cat /tmp/ops.txt
aarch64-linux-gnu-objdump -d $B | grep -c 'paciasp\|hint\s*#0x19'
aarch64-linux-gnu-objdump -d $B | grep -c '__stack_chk_fail'
aarch64-linux-gnu-objdump -d $B | grep -c 'mrs.*tpidr_el0'
