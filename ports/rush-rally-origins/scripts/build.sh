#!/bin/bash
# Compila o carregador no WSL (sysroot Debian 13 arm64)
set -e
cd /mnt/d/Projetos/ports/rush-rally-origins/src
make -j4 "$@" 2>&1
f=../build/rushrally
file $f; sha256sum $f
readelf -dW $f | awk '/NEEDED/{print $NF}' | tr '\n' ' '; echo
objdump -T $f | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -1
