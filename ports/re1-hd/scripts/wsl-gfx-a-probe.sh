#!/bin/bash
R=~/re1-hd-work/RE1-Remake-Recomp/framework/third_party
SETUP="/mnt/c/Users/usuario/Downloads/resident_evil_hd_remaster_85280/setup_resident_evil_hd_remaster_1.0_gog_(85280).exe"
which meson; meson --version
ls $R/dxbc-spirv | head; ls $R/dxbc-spirv/submodules/spirv_headers/include 2>&1 | head -3
ls $R/spirv-cross/CMakeLists.txt; git -C $R/spirv-cross log -1 --oneline; git -C $R/dxbc-spirv log -1 --oneline
innoextract -l "$SETUP" 2>/dev/null | grep -i "sa/dx9" | head -20
innoextract -l "$SETUP" 2>/dev/null | grep -ic "sa/dx9"
glslangValidator --version | head -2
ls ~/re1-hd-work
