#!/bin/bash
# swap comprimida (zram) so durante a sessao. Opcional: se algo falhar, o jogo roda assim mesmo.
# Uso: zram-session.sh start|stop [pasta-do-relatorio]   (SMQ_ZRAM_MB=512 para mudar o tamanho)
set -u
mode=${1:-}; rep=${2:-.}; mb=${SMQ_ZRAM_MB:-512}
state="$rep/zram-device"
case "$mode" in
 start)
  [ "${SMQ_NO_ZRAM:-0}" = 1 ] && exit 0
  if awk 'NR>1{s+=$3}END{exit !(s>262144)}' /proc/swaps; then echo "[zram] ja existe swap: nada a fazer"; exit 0; fi
  sudo -n modprobe zram 2>/dev/null || true
  dev=$(sudo -n zramctl --find --size "${mb}M" --algorithm lz4 2>/dev/null || sudo -n zramctl --find --size "${mb}M" 2>/dev/null) || { echo "[zram] indisponivel"; exit 1; }
  sudo -n mkswap "$dev" >/dev/null 2>&1 && sudo -n swapon -p 100 "$dev" 2>/dev/null || { sudo -n zramctl --reset "$dev" 2>/dev/null; echo "[zram] falhou ao ativar"; exit 1; }
  echo "$dev" >"$state"; echo "[zram] $dev ${mb}M ativo" ;;
 stop)
  [ -f "$state" ] || exit 0
  dev=$(cat "$state"); sudo -n swapoff "$dev" 2>/dev/null; sudo -n zramctl --reset "$dev" 2>/dev/null; rm -f "$state"; echo "[zram] $dev removido" ;;
 *) echo "uso: $0 start|stop [pasta]"; exit 2 ;;
esac
