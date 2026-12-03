#!/bin/bash
set -eu
spirv-dis "$HOME/sw/aw-spv/85ad86ea910354b5.spv" -o /mnt/d/Projetos/ports/animal-well/build/final.spvasm
command -v spirv-cross || true
git -C "$HOME/sw/droidplay-core" status --short
