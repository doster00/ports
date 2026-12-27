#!/bin/bash
cd ~/work/psychonauts-nx; chmod +x tools/linux/a64cc
D=build/game-code/sound-dlls/linux/objects
S=$HOME/work/sysroot-trixie-arm64-psy
tools/linux/a64cc --target=aarch64-linux-gnu --sysroot=$S -std=c11 -march=armv8-a+crc -mtune=cortex-a35 -ffp-contract=off -DPSYNX_LINUX_HANDHELD -DPSYCH_GLES=1 \
  -I runtime/guest/fast_functions -DPSYNX_ABI_CHECK_STACK_ONLY -I runtime/switch/stack_check -Wno-error=int-conversion -O2 -fwrapv -fno-strict-aliasing -DRECOMP_ABI_CHECK \
  -Werror=implicit-function-declaration -I references/sh2-nx/third_party/xboxrecomp/templates/runtime -I $D -c $D/function-30001000.c -o /tmp/t.o && echo compile-ok
tools/linux/a64cc -print-prog-name=cc1
tools/linux/a64cc -std=c11 -c -x c - -o /tmp/t2.o -H <<<'#include <stdio.h>
#include <stdlib.h>
int f(void){return getenv("x")!=0;}' 2>&1 | head -4
