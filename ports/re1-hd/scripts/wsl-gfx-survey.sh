#!/bin/bash
# Leitura apenas: rota grafica (DXVK x Mali-G52, subconjunto D3D9). Nao compila nada.
R=~/re1-hd-work/RE1-Remake-Recomp
D=$R/framework/third_party/dxvk
OUT=/mnt/d/Projetos/ports/re1-hd/experiments/gfx-survey
mkdir -p $OUT
cd $D && git log -1 --format='%H %cd %s' > $OUT/dxvk-commit.txt; git describe --tags --always >> $OUT/dxvk-commit.txt 2>&1
ls src/dxvk > $OUT/dxvk-files.txt
for f in src/dxvk/dxvk_adapter.cpp src/dxvk/dxvk_extensions.h src/dxvk/dxvk_device_info.h src/dxvk/dxvk_device_info.cpp src/d3d9/d3d9_device.cpp src/d3d9/d3d9_adapter.cpp src/d3d9/d3d9_interface.cpp; do
  [ -f $f ] && cp $f $OUT/$(basename $f).txt
done
cd $R
ls -la src/render > $OUT/rn-files.txt
cp patches.txt native.txt $OUT/ 2>/dev/null
for f in src/render/*; do cp "$f" $OUT/rn-$(basename $f).txt; done
cp framework/win32/runtime/d3d9_bridge.cpp $OUT/d3d9_bridge.cpp.txt
ls framework/win32/runtime > $OUT/runtime-files.txt
ls framework/win32/tools > $OUT/tools-files.txt
cp framework/win32/dxvk.mk $OUT/dxvk.mk.txt 2>/dev/null
grep -rn -i "shader\|spirv\|dxbc\|msl" Makefile framework/win32/win32.mk | head -60 > $OUT/shader-build.txt
ls tools > $OUT/re1-tools.txt
echo ok
