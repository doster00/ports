#!/bin/bash
# WSL: bash src/c4fix/build.sh -> build/c4fix/libGL.so.1 (aarch64; needs only dlsym@GLIBC_2.17)
set -e; cd "$(dirname "$0")/../.."; mkdir -p build/c4fix/stub
# link-time stand-in, so that the library needs "libGL.so.1": at run time that is core4es's (LD_LIBRARY_PATH)
echo "void glDrawBuffers(void){}" | aarch64-linux-gnu-gcc -shared -fPIC -x c -o build/c4fix/stub/libGL.so -Wl,-soname,libGL.so.1 -
aarch64-linux-gnu-gcc -O2 -shared -fPIC -Wall -o build/c4fix/libGL.so.1 src/c4fix/c4fix.c \
  -Wl,-soname,libc4fix.so -Wl,-Bsymbolic -Wl,--no-as-needed -L build/c4fix/stub -lGL -ldl -Wl,-z,lazy
aarch64-linux-gnu-strip build/c4fix/libGL.so.1
aarch64-linux-gnu-readelf -dV build/c4fix/libGL.so.1 | grep -E "NEEDED|SONAME|GLIBC_"
