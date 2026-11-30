#!/bin/bash
set -eu
cd ~/nsmbw/base-vgx
sed -n '275,410p' runtime/include/abi_bridge.h
grep -n 'kIndirectDispatchCacheEntries\|FindFastRaw' runtime/include/abi_bridge.h
grep -n 'RoundedBinary\|PpcRoundToSingle' translator/src/Translator.Core/CodeGen/CxxLinearCodeGenerator*.cs | head -25
md5sum runtime/include/abi_bridge.h
