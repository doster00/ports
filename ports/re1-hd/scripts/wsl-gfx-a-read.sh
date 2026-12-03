#!/bin/bash
D=~/re1-hd-work/RE1-Remake-Recomp/framework/third_party/dxbc-spirv
sed -n '/struct Options/,/};/p' $D/spirv/spirv_builder.h
grep -n "PhysicalStorageBuffer\|BufferDeviceAddress\|eLegacyConst\|eCbv" $D/spirv/spirv_builder.cpp | head -30
grep -rn "struct Options" -A25 $D/sm3/sm3_converter.h | head -40
grep -n "Legacy\|Options\|struct" $D/ir/passes/ir_pass_lower_io.h | head -40
which spirv-dis spirv-val
