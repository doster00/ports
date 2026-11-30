#!/bin/bash
set -eu
cd ~/nsmbw/base-vgx
sed -n '5110,5165p' third_party/vgx/src/vgx_backend_gl.cpp
sed -n '9410,9630p' third_party/vgx/src/vgx_backend_gl.cpp
sed -n '9840,9970p' third_party/vgx/src/vgx_backend_gl.cpp
grep -nE 'WAIT|wait|retrace|sleep|rate:' runtime/src/hle/vi.cpp runtime/src/display_settings.cpp | head -100
grep -nE 'CMAKE_CXX_COMPILER:|CMAKE_BUILD_TYPE:|CMAKE_CXX_FLAGS:|PGO|PROFILE|MAX_PAGE' ~/nsmbw/build-a64-pgouse-fpg/CMakeCache.txt
