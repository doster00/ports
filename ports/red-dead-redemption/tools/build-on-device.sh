#!/bin/bash
# Builds rdloader on the device itself (aarch64, against the image's SDL2).
# Run over SSH from the project folder copied to the device, e.g. /home/ark/rd-build (outside ports: it is not part of the port).
# Installs the build tools first (changes the device's system: needs the owner's OK).
set -e
cd "$(dirname "$0")/.."
sudo apt-get update
sudo apt-get install -y g++ make pkg-config zlib1g-dev python3-venv libbsd-dev libmd-dev libzip-dev
# gmloader-next's generate_libc.py needs the pre-19 clang Python bindings (clang.enumerations,
# the old BaseEnumeration): Debian 13 ships 19, so use PyPI's libclang 16 (bundles libclang.so)
# in a venv of its own, outside the system's Python.
VENV="$HOME/.cache/hd-venv"
[ -x "$VENV/bin/python3" ] || python3 -m venv "$VENV"
"$VENV/bin/python3" -c "import clang.enumerations" 2>/dev/null || "$VENV/bin/pip" install -q "libclang==16.0.6"
[ -d third_party/gmloader-next/loader ] || bash tools/get-deps.sh
# PyPI's libclang has no compiler headers of its own (stddef.h...): hand it GCC's and libstdc++'s
GCCV=$(gcc -dumpversion | cut -d. -f1)
TRIPLE=$(gcc -dumpmachine)
INCS="/usr/lib/gcc/$TRIPLE/$GCCV/include /usr/include/c++/$GCCV /usr/include/$TRIPLE/c++/$GCCV /usr/include/$TRIPLE /usr/include"
PATH="$VENV/bin:$PATH" make -j2 LLVM_INC="$INCS"
ls -l port/rdr/rdloader
