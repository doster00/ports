#!/bin/bash
# Compila o carregador no WSL e confere o bloco TLS reservado (deve ser offset 0 do PT_TLS)
set -e
cd /mnt/d/Projetos/ports/wonderboy/src
make -j4 "$@" 2>&1
f=../build/wonderboy
sha256sum $f
readelf -lW $f | grep TLS
readelf -sW $f | grep -E 'TLS' 
