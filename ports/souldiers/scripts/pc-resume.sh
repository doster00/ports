#!/bin/bash
# WSL: espera um pc-setup.sh em andamento terminar e continua o setup do ponto em que parou; gera build/inst.tar (só para o console do usuário)
S=/mnt/d/Projetos/ports/souldiers; G=$HOME/gk/so-inst/souldiers
while pgrep -f "$G/setup/patchscript|\./setup/patchscript" >/dev/null; do sleep 2; done
export QEMU_LD_PREFIX=/usr/aarch64-linux-gnu LD_LIBRARY_PATH=$HOME/gk/arm64-lib PMU_TPK=$(find $HOME/gk/venv -path '*UnityPy/resources/lzma.tpk' | head -1)
export GAMEDIR=$G DEVICE_ARCH=aarch64 controlfolder=$HOME/gk/so-inst
if [ ! -f $G/.setup_done ]; then bash $G/setup/patchscript > $S/experiments/pc-setup2.log 2>&1; echo "rc=$?"; fi
tail -15 $S/experiments/pc-setup2.log | cut -c1-220
[ -f $G/.setup_done ] || exit 1
du -sh $G $G/Game_Data; ls -la $G; cd $HOME/gk/so-inst && tar cf $S/build/inst.tar souldiers && ls -la $S/build/inst.tar
