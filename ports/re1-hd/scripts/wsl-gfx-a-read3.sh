#!/bin/bash
D=~/re1-hd-work/RE1-Remake-Recomp/framework/third_party/dxbc-spirv
sed -n 13,24p $D/ir/passes/ir_pass_lower_min16.h
grep -n "struct Options" -A40 $D/ir/passes/ir_pass_arithmetic.h | grep -i "16\|bool" | head -20
grep -n "legacy_f16\|LegacyF16\|f16" $D/sm3/sm3_converter.cpp | head -10
