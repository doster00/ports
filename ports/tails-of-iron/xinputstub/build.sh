#!/bin/bash
# Compila os stubs armv7 (bionic) do port no Windows (Git Bash) com o NDK r23b já baixado.
# Saída: D:/Projetos/ports/tailsofiron/stubs/{libXInputInterface,libhid,libsetupapi}.so
set -e
D=/d/Projetos/ports/tailsofiron
N=/d/Projetos/ports/infinitevania/donors/android-ndk-r23b/toolchains/llvm/prebuilt/windows-x86_64/bin
CC="$N/armv7a-linux-androideabi19-clang.cmd"
F="-shared -O2 -fPIC -Wl,--hash-style=both"
mkdir -p $D/stubs
"$CC" $F -Wl,-soname,libXInputInterface.so -o $D/stubs/libXInputInterface.so $D/xinputstub/xinputstub.c
"$CC" $F -DHID -Wl,-soname,libhid.so -o $D/stubs/libhid.so $D/xinputstub/winhidstub.c
"$CC" $F -DSETUPAPI -Wl,-soname,libsetupapi.so -o $D/stubs/libsetupapi.so $D/xinputstub/winhidstub.c
"$N/llvm-strip.exe" $D/stubs/*.so
sha256sum $D/stubs/*.so
