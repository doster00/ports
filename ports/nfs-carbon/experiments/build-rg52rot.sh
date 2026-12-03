#!/bin/bash
set -euo pipefail
cd -- "$(dirname -- "$0")"

aarch64-linux-gnu-gcc -O2 -Wall -shared -fPIC -I/usr/include/libdrm \
    -o ../patch/nfsc-carbon/libs/rg52rot.so rg52rot-carbon.c -ldl -pthread
