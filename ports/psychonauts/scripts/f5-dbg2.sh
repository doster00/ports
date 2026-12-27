#!/bin/bash
S=$HOME/work/sysroot-trixie-arm64-psy; W=$HOME/work/psychonauts-nx
chmod +x $W/build/linux/v1/psychonauts.aarch64
qemu-aarch64 -L $S $W/build/linux/v1/psychonauts.aarch64 --help; echo rc=$?
