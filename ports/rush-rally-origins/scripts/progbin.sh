#!/bin/bash
SO=~/rush-rally-origins-work/gamedata/lib/arm64-v8a/libRushRallyRemastered.so
aarch64-linux-gnu-readelf -rW $SO 2>/dev/null | grep -i -E "Binary|glGetIntegerv|glGetString"
echo ---
strings -n 6 $SO | grep -i -E "binary|shadercache|ShaderCache" | grep -v -i -E "ffmpeg|codec|mpeg|^_ZN?S" | sort -u | head -30
echo ---
aarch64-linux-gnu-nm -D -C --defined-only $SO 2>/dev/null | grep -i -E "shadercache|ProgramBinary|ShaderBinary" | head -20
