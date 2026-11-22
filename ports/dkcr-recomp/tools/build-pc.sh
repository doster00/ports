#!/bin/bash
# Build check on the PC (WSL, x86-64): compiles the generated C and the minimal runtime.
# Objects live in ~/dkcr-build (native filesystem); the log goes there too.
set -u
cd "$(dirname "$0")/.." || exit 1
B="$HOME/dkcr-build"
mkdir -p "$B"
make -j"$(nproc)" BUILD="$B" "$@" > "$B/build.log" 2>&1
rc=$?
grep -c -E '\berror\b' "$B/build.log" | sed 's/^/errors: /'
grep -E '\berror\b|undefined reference|Error [0-9]' "$B/build.log" | head -20
ls -la "$B/selftest" 2>/dev/null && size "$B/selftest" | tail -1
exit $rc
