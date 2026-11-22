#!/bin/bash
# God of War Collection (port NextOS V7) no RG52 Mini / dArkOS: patch RG52.
# Roda o jogo numa unidade systemd propria (o EmulationStation e parado e volta sozinho ao sair).
PORTDIR="$(cd "$(dirname "$0")" && pwd)"
SCRIPT="$PORTDIR/gow-collection-vita/rg52/run-rg52.sh"
if [ ! -f "$SCRIPT" ]; then echo "Patch RG52 nao encontrado em $SCRIPT"; exit 1; fi
SUDO=""; [ "$(id -u)" = 0 ] || SUDO="sudo -n"
if command -v systemd-run >/dev/null 2>&1; then
  exec $SUDO systemd-run --collect --no-block --unit=gow-rg52 \
    --property='ExecStopPost=/bin/systemctl start emulationstation' /bin/bash "$SCRIPT"
fi
exec $SUDO /bin/bash "$SCRIPT"
