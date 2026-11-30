#!/bin/bash
set -eu
cd ~/nsmbw/base-vgx
sed -n '520,630p' third_party/vgx/src/vgx_backend_gl.cpp
sed -n '4750,4895p' third_party/vgx/src/vgx_backend_gl.cpp
find runtime -iname '*invoke*' -o -iname '*dispatch*'
grep -Rln 'ResolveIndirect\|InvokeIndirect' runtime/include runtime/src | head -20
grep -nE 'CMAKE_CXX_COMPILER|CMAKE_MAKE_PROGRAM' ~/nsmbw/build-a64-pgouse-fpg/CMakeCache.txt
ls -lh ~/nsmbw/build-a64-pgouse-fpg/WiiCompiled*
