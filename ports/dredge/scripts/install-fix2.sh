#!/bin/bash
# install-fix2.sh [ip]: roda no Windows (Git Bash). Copia build/ua_host64-fix2 para o RG43H,
# guarda o atual (correcao 1) como ua_host64.fix1, confere sha256 e inicia o dev-watch.
# Recusa se o ua_host64 estiver rodando (nao trocar .so/binario com o jogo aberto).
set -e
IP=${1:-$CONSOLE_IP}; H=ark@$IP
D=$(cd "$(dirname "$0")/.." && pwd)
WANT=c3c1a1b2b2a081473126a403f5799584c1bc42daaa8e62e2c5049673d3411053
SSH="ssh -o BatchMode=yes -o ConnectTimeout=8 $H"
$SSH 'pgrep -x ua_host64 >/dev/null && { echo "ua_host64 rodando: feche o jogo"; exit 1; } ; true'
DEST=$($SSH 'find /roms/ports/dredge -maxdepth 3 -name ua_host64 -type f | head -1')
[ -n "$DEST" ] || { echo "ua_host64 nao achado no cartao"; exit 1; }
echo "destino: $DEST"
$SSH "sha256sum '$DEST'"
scp -o BatchMode=yes "$D/build/ua_host64-fix2" "$H:/tmp/ua_host64-fix2"
$SSH "set -e; [ -f '$DEST.fix1' ] || cp '$DEST' '$DEST.fix1'; cp /tmp/ua_host64-fix2 '$DEST'; chmod +x '$DEST' 2>/dev/null || true; sha256sum '$DEST'" | tee /dev/stderr | grep -q $WANT && echo "fix2 instalado (sha ok)"
scp -o BatchMode=yes "$D/scripts/dev-watch.sh" "$H:/tmp/dev-watch.sh"
$SSH 'chmod +x /tmp/dev-watch.sh; setsid nohup bash /tmp/dev-watch.sh fix2 >/dev/null 2>&1 < /dev/null & echo "observador iniciado (/tmp/dredge-fix2)"'
