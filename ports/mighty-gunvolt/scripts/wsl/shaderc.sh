#!/bin/bash
# Compila build/shaderc/libewshaderc.a (glslang + SPIRV-Cross + ew_shaderc.cpp) para aarch64 com o Zig.
G=${GLSLANG:-$HOME/work/rexsdk-host/rexglue-sdk/thirdparty/glslang}; S=${SPIRV_CROSS:-$HOME/re1-hd-work/RE1-Remake-Recomp/framework/third_party/spirv-cross}
P=/mnt/d/Projetos/ports/mightygunvolt-nx; B=$HOME/mgv/shaderc; [ -d $B/o ] || { mkdir -p $B; cp -r $HOME/eastward/shaderc/o $B/; rm -f $B/o/ew_shaderc.o; }; mkdir -p $B/o $B/inc/glslang $P/build/shaderc
cp $HOME/work/rexsdk-host/rexglue-sdk/out/build/linux-amd64/include/glslang/build_info.h $B/inc/glslang/
# TBuiltInResource padrão, tirado do próprio glslang
{ echo '#include "glslang/Include/ResourceLimits.h"'; sed -n '/^const TBuiltInResource DefaultTBuiltInResource/,/}};/p' $G/StandAlone/ResourceLimits.cpp | sed 's/^const TBuiltInResource DefaultTBuiltInResource/static const TBuiltInResource ew_limits/'; } > $B/inc/ew_limits.h
F="-target aarch64-linux-gnu.2.27 -mcpu=cortex_a35 -std=c++17 -O2 -ffunction-sections -fdata-sections -DNDEBUG -DGLSLANG_OSINCLUDE_UNIX -fvisibility=hidden -w -I$B/inc -I$G -I$S"
SRC="$(ls $G/glslang/MachineIndependent/*.cpp $G/glslang/MachineIndependent/preprocessor/*.cpp $G/glslang/GenericCodeGen/*.cpp $G/OGLCompilersDLL/*.cpp $G/glslang/OSDependent/Unix/ossource.cpp) $G/SPIRV/GlslangToSpv.cpp $G/SPIRV/InReadableOrder.cpp $G/SPIRV/Logger.cpp $G/SPIRV/SpvBuilder.cpp $G/SPIRV/SpvPostProcess.cpp $G/SPIRV/doc.cpp $S/spirv_cross.cpp $S/spirv_cfg.cpp $S/spirv_cross_parsed_ir.cpp $S/spirv_parser.cpp $S/spirv_glsl.cpp $P/src/mgv-nx/shaderc/ew_shaderc.cpp"
export F B; for s in $SRC; do o=$B/o/$(basename $s .cpp).o; [ $o -nt $s ] || echo $s; done | xargs -r -P 6 -I{} sh -c 'zig c++ $F -c {} -o $B/o/$(basename {} .cpp).o || echo FALHOU {}' 2>&1 | grep -E "error|FALHOU" | head -20
rm -f $P/build/shaderc/libewshaderc.a; zig ar rcs $P/build/shaderc/libewshaderc.a $B/o/*.o && ls -la $P/build/shaderc
