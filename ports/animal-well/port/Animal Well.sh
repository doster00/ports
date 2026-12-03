#!/bin/bash
# Animal Well (edição Nintendo Switch 1.0.10) no RG43H — runtime DroidPlay Core portado para Linux (doster00).
# Precisa dos módulos do jogo já reescritos em animalwell/patched e dos shaders em animalwell/spv (gerados no PC a partir do jogo do próprio usuário).
# Sair: SELECT + START.
PORT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/animalwell" && pwd -P) || exit 1
unset LD_PRELOAD LD_LIBRARY_PATH
# fora do cgroup do EmulationStation: assim o run.sh pode parar o ES (para liberar a tela e a memória) e religá-lo no fim
if command -v systemd-run >/dev/null && sudo -n true 2>/dev/null; then
  exec sudo -n systemd-run --unit="animalwell-$(id -u)" --collect --wait --uid="$(id -un)" --gid="$(id -gn)" \
    --working-directory="$PORT_DIR" /usr/bin/setsid --fork --wait /bin/bash "$PORT_DIR/run.sh"
fi
exec setsid --fork --wait /bin/bash "$PORT_DIR/run.sh"
