#!/bin/bash
set -euo pipefail

port=/mnt/d/Projetos/ports/infernax
binary="$port/build/bin/infernax-nvn"
test -f "$binary"
file "$binary"
sha256sum "$binary"
readelf -h "$binary" | grep -E 'Class:|Machine:'
readelf --version-info "$binary" | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -n 8
for script in "$port"/scripts/*.sh "$port"/port/*.sh; do
    bash -n "$script"
done
