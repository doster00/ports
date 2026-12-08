#!/bin/bash
# Gera build/guest/nvn_shader_sources.h (catálogo GLSL ES 3.20) a partir dos .NVN da RomFS extraída.
# Roda no Git Bash do Windows (chama cpp e glslangValidator no WSL). Saída de conferência em build/gles-work/.
cd "$(dirname "$0")/.."
python -I scripts/nvn_glslc_to_gles.py gamedata/romfs/PROGRAMS src/tl2/shaders/Include_Switch_gles.console \
  Include_Switch.console build/guest/nvn_shader_sources.h --work build/gles-work --fixups src/tl2/shaders/fixups.py
