#!/bin/bash
# Recompila tradutor + runtime e limpa o cache de shaders do PC.
D=/mnt/d/Projetos/ports/mightygunvolt-nx/scripts/wsl
bash $D/shaderc.sh | grep -v "^total\|^d\|^-" ; bash $D/build.sh | grep -E "exit|error|undefined"; rm -rf ~/mgv/shader-cache
