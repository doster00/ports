#!/bin/bash
# Gera <saida>/ = cópia de dm/android/compat do DroidPlay Core ajustada para Linux/glibc, mais os substitutos de compat/ do dmlinux.
# Uso: gen-compat.sh <checkout droidplay> <saida>
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$2"; mkdir -p "$2"
cp -r "$1/dm/android/compat/." "$2/"
cp -r "$HERE/compat/." "$2/"
sed -i -e 's|^#error "dm_android.h is for Android builds only"|// dmlinux: glibc, sem bionic|' \
       -e 's|^static inline int getdtablesize(void)|#define getdtablesize dm_getdtablesize\nstatic inline int dm_getdtablesize(void)|' \
       -e '0,/^#pragma once/s//#pragma once\n#include <stdbool.h>/' \
       "$2/dm_android.h"
