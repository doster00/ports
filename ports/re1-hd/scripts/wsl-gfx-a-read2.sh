#!/bin/bash
D=~/re1-hd-work/RE1-Remake-Recomp/framework/third_party/dxbc-spirv
sed -n 100,140p $D/spirv/spirv_builder.cpp
grep -n "cbvAsSsbo" -A12 $D/spirv/spirv_builder.cpp | sed -n 1,60p
sed -n 1735,1760p $D/spirv/spirv_builder.cpp
sed -n 2815,2835p $D/spirv/spirv_builder.cpp
