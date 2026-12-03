#!/bin/bash
# Compila tables.c e code_0000.c do C gerado (GOG) para aarch64 Linux, só checagem.
W=~/re1-hd-work; R=$W/RE1-Remake-Recomp; cd $W/gog
F="-O2 -w -I$R/framework/win32/runtime -DRT_RELAX_FP"
for f in gen/tables.c gen/code_0000.c; do
  /usr/bin/time -f "%e s %M KB" clang --target=aarch64-linux-gnu $F -c $f -o /tmp/probe.o 2>&1 | tail -8; echo "$f rc=${PIPESTATUS[0]}"
done
