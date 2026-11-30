#!/bin/bash
set -eu
cd ~/nsmbw/base-vgx
grep -nE 'CopyTexture\(|Tex&|Tex \*|struct Tex|BindTexForEdit|SanitizeCopyOnlyClear|CopyTex\(' third_party/vgx/src/vgx_backend_gl.cpp | tail -45
grep -nE 'Resolve|Lookup|Invoke' runtime/include/ppc*.h | head -60 || true
find . -maxdepth 3 -iname '*translat*' -o -iname '*dispatch*'
sed -n '963,1046p' runtime/src/hle/vi.cpp
sed -n '1170,1300p' runtime/src/hle/vi.cpp
grep -nE 'beprof|GXV_BE_PROF' third_party/vgx/src/vgx_backend_gl.cpp | head -25
