#!/bin/bash
for t in clang aarch64-linux-gnu-gcc aarch64-linux-gnu-g++ cmake ninja python3 dotnet glslc glslangValidator; do printf "%-24s %s\n" $t "$(command -v $t || echo -)"; done
clang --version 2>/dev/null | head -1; aarch64-linux-gnu-gcc --version 2>/dev/null | head -1
ls -d /tmp/ts-sysroot/root 2>/dev/null; ls ~/aw 2>/dev/null | head; ls /usr/aarch64-linux-gnu/lib 2>/dev/null | head -3
python3 -c "import lz4, capstone; print('lz4/capstone ok')" 2>&1 | tail -1
df -h ~ | tail -1
