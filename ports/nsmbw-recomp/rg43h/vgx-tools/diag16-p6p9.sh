#!/bin/bash
set -eu
cd ~/nsmbw/base-vgx
grep -n 'InvokeIndirectCpu\|LookupCpuThunk\|FindFunction\|ResolveFunction' runtime/include/abi_bridge.h runtime/src/abi_bridge.cpp
grep -Rn 'float).*double\|Fadds\|FADDS\|fadds' translator/src/Translator.Core | head -25
sed -n '1,160p' runtime/src/abi_bridge.cpp
grep -n 'glCopyTexSubImage2D\|GL_TEXTURE_SWIZZLE_A\|GL_ALPHA\|GL_ONE' third_party/vgx/src/vgx_backend_gl.cpp | tail -15
