#!/bin/bash
cd ~/work/psychonauts-nx
O=build/game-code/whole-game-program/objects
U=${1:-unit-005ac000}
B="-std=c11 -march=armv8-a+crc -mtune=cortex-a35 -ffp-contract=off -DPSYNX_LINUX_HANDHELD -DPSYCH_GLES=1 -I runtime/guest/fast_functions -DPSYNX_ABI_CHECK_STACK_ONLY -I runtime/switch/stack_check -Wno-error=int-conversion -O2 -fwrapv -fno-strict-aliasing -DRECOMP_ABI_CHECK -I references/sh2-nx/third_party/xboxrecomp/templates/runtime -I $O"
t() { tools/linux/a64cc $B "$@" -c $O/$U.c -o /tmp/ft.o 2>/tmp/ft.err || { head -5 /tmp/ft.err; return; }; printf "%-70s text=%s insns=%s\n" "$*" "$(aarch64-linux-gnu-size /tmp/ft.o | awk 'NR==2{print $1}')" "$(aarch64-linux-gnu-objdump -d /tmp/ft.o | grep -cP '^\s+[0-9a-f]+:\t')"; }
t
t -ftls-model=local-exec -mtls-size=12
t -fno-stack-protector -fno-stack-clash-protection -U_FORTIFY_SOURCE
t -ftls-model=local-exec -mtls-size=12 -fno-stack-protector -fno-stack-clash-protection -U_FORTIFY_SOURCE
t -ftls-model=local-exec -mtls-size=24
t -mtls-size=12
