# WSL: builds libkynnative.so for aarch64 and x86_64 (glibc symbols kept old: see readelf output)
set -e
cd "$(dirname "$0")/.."; W=~/work/kynseed; mkdir -p build/out/native
[ -d $W/libdeflate ] || GIT_TERMINAL_PROMPT=0 git clone -q --depth 1 -b v1.22 https://github.com/ebiggers/libdeflate $W/libdeflate
D=$W/libdeflate
for a in aarch64 x86_64; do
  CC=gcc; [ $a = aarch64 ] && CC=aarch64-linux-gnu-gcc
  $CC -O3 -fPIC -shared -fvisibility=hidden -Wall -Wno-nonnull-compare -I$D src/native/kynnative.c $D/lib/deflate_decompress.c $D/lib/zlib_decompress.c $D/lib/adler32.c $D/lib/utils.c \
     $( [ $a = aarch64 ] && echo $D/lib/arm/cpu_features.c || echo $D/lib/x86/cpu_features.c ) -o build/out/native/libkynnative.$a.so -ldl
  readelf -V build/out/native/libkynnative.$a.so | grep -o 'GLIBC_[0-9.]*' | sort -uV | tr '\n' ' '; echo $a
done
