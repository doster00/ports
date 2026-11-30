#!/bin/bash
set -eu
cd ~/nsmbw/base-vgx
sed -n '590,710p' runtime/include/abi_bridge.h
sed -n '450,545p' translator/src/Translator.Core/CodeGen/CxxLinearCodeGenerator.Inlines.cs
grep -nE 'FindRaw|Resolve|Lookup' runtime/include/abi_bridge.h | tail -25
sed -n '1,95p' third_party/vgx/src/vgx_backend_gl.cpp
