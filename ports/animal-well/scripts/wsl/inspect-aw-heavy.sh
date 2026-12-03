#!/bin/bash
set -eu
for k in 0beb3e2482cee6fa 4ff61e31c7956800; do
  spirv-dis "$HOME/sw/aw-spv/$k.spv" -o "/mnt/d/Projetos/ports/animal-well/build/$k.spvasm"
done
