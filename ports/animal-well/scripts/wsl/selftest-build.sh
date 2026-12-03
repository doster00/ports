#!/bin/bash
# NSO sintético do DroidPlay (sem dados de jogo) → reescrita alvo android (x18) → pacote para o RG43H.
set -e
cd ~/sw/droidplay-core
[ -d ~/sw/venv-dm ] || python3 -m venv ~/sw/venv-dm
~/sw/venv-dm/bin/pip -q install lz4 capstone
PY=~/sw/venv-dm/bin/python
OUT=~/sw/selftest; rm -rf $OUT; mkdir -p $OUT/mod $OUT/patched
$PY dm/android/tests/selftest_nso.py clang llvm-objcopy-21 $OUT/mod/main.nso
ls -la $OUT/mod
DM_TARGET=android $PY dm/tools/patch_nso.py $OUT/mod/main.nso $OUT/patched main 2>&1 | tail -15
ls -la $OUT/patched
mkdir -p $OUT/pkg && cp ~/sw/dmprobe2/dmhost $OUT/pkg/ && cp -r $OUT/patched $OUT/pkg/
sha256sum $OUT/pkg/dmhost
tar -C $OUT/pkg -czf /mnt/d/Projetos/ports/animal-well/build/dmhost-selftest.tgz .
ls -la /mnt/d/Projetos/ports/animal-well/build/dmhost-selftest.tgz
