#!/bin/bash
# WSL: copia a saida de build-pmhwdec.sh para build/pmhwdec do port, com as licencas
set -e
D=/mnt/d/Projetos/ports/souldiers/build/pmhwdec
mkdir -p "$D"
cp ~/gk/pmhwdec-out/armhf/* "$D"/
cp ~/gk/pmhwdec-out/src/pmhwdec/LICENSE "$D"/LICENSE.pmhwdec.txt
printf 'libpmhwdec.so.1, pmhwdec-test: Knifethrower, https://github.com/Knifethrower/pmhwdec (commit %s), LGPL-2.1-or-later.\nlibrockchip_mpp.so: Rockchip MPP 1.1.0, https://github.com/rockchip-linux/mpp, Apache-2.0 (LICENSE.mpp.txt).\nBuilt with portmaster-unity tools/pmhwdec/build.sh (armhf part only).\n' "$(git -C ~/gk/pmhwdec-out/src/pmhwdec rev-parse --short HEAD)" > "$D"/SOURCES.txt
ls -la "$D"; sha256sum "$D"/*.so* "$D"/pmhwdec-test
