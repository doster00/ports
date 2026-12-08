#!/usr/bin/env python3
"""Ajusta o launcher que `pmu port new` gera para o Tails of Iron (R36S, 1 GB). Idempotente.

1. ES fechado durante o jogo (libera ~100-230 MB): o launcher se relança como serviço (systemd-run) que para o ES;
   ExecStopPost o religa mesmo se o jogo cair. Arquivo ports/tailsofiron/keepes mantém o ES aberto.
   (port-knowledge/entries/launcher-fecha-es.md)
2. Sessão de memória, só em aparelhos com <= 1,1 GB: zram EXTRA desta sessão (zram-control/hot_add, a zram0 do
   firmware fica intacta) de TI_ZRAM_MB (512) e vm page-cluster=0, swappiness=100, min_free_kbytes>=16384,
   vfs_cache_pressure=50; tudo desfeito ao sair. Medido 08/12/2026: o 1º nível precisa de ~1 GB de zram no total.
3. port_clocks.py (do port Infernax de terceiros, via Olija): DDR 666 MHz, GPU 520 MHz, CPU performance, guarda
   térmica; restaura ao sair. TI_CLOCKS=0 desliga.
uso: launcher-patch.py "<launcher>.sh"
"""
import sys

p = sys.argv[1]
s = open(p, encoding='utf-8').read()
if 'TI_DETACHED' in s:
    print('launcher já ajustado')
    sys.exit(0)

ES = r'''
# ---- O EmulationStation fecha durante o jogo (no R36S libera ~100-230 MB) e volta ao sair.
# Para mantê-lo aberto, crie um arquivo vazio chamado keepes em ports/tailsofiron/.
TI_SELF=$(readlink -f "$0")
if [ -z "${TI_DETACHED:-}" ] && [ ! -f "$(dirname "$TI_SELF")/tailsofiron/keepes" ] \
   && systemctl is-active --quiet emulationstation 2>/dev/null \
   && command -v systemd-run >/dev/null && sudo -n true 2>/dev/null; then
  exec sudo -n systemd-run --unit="tailsofiron-port" --collect --wait --quiet \
    --uid="$(id -un)" --gid="$(id -gn)" -p "ExecStopPost=+/bin/systemctl start emulationstation" \
    -E TI_DETACHED=1 -E HOME="$HOME" -E TERM="${TERM:-linux}" -E LANG="${LANG:-C.UTF-8}" \
    /bin/bash "$TI_SELF"
fi
if [ "${TI_DETACHED:-}" = 1 ] && systemctl is-active --quiet emulationstation 2>/dev/null; then
  sudo -n systemctl stop emulationstation
fi
'''

SESSION = r'''
# ---- Tails of Iron em 1 GB: zram extra desta sessão + vm + relógios, desfeitos ao sair (também se o jogo cair).
ti_zn=; ti_vm=; ti_clocks=0; ti_guard=
ti_restore() {
  [ -n "$ti_guard" ] && $ESUDO kill "$ti_guard" 2>/dev/null; ti_guard=
  [ "$ti_clocks" = 1 ] && $ESUDO python3 "$GAMEDIR/port_clocks.py" restore; ti_clocks=0
  if [ -n "$ti_vm" ]; then
    set -- $ti_vm
    echo $1 | $ESUDO tee /proc/sys/vm/page-cluster >/dev/null; echo $2 | $ESUDO tee /proc/sys/vm/swappiness >/dev/null
    echo $3 | $ESUDO tee /proc/sys/vm/min_free_kbytes >/dev/null; echo $4 | $ESUDO tee /proc/sys/vm/vfs_cache_pressure >/dev/null
    ti_vm=
  fi
  if [ -n "$ti_zn" ]; then
    $ESUDO swapoff /dev/zram$ti_zn 2>/dev/null || $ESUDO /sbin/swapoff /dev/zram$ti_zn 2>/dev/null
    echo $ti_zn | $ESUDO tee /sys/class/zram-control/hot_remove >/dev/null && echo "zram$ti_zn removed"
    ti_zn=
  fi
}
trap 'ti_restore; pmhwdec_restore; pm_message_end' EXIT
trap 'exit 143' TERM INT HUP
ti_ram=$(awk '/MemTotal/{print int($2/1024)}' /proc/meminfo)
if [ "${ti_ram:-0}" -le 1126 ] && [ "${TI_ZRAM_MB:-512}" -gt 0 ] && [ -w /sys/class/zram-control/hot_add -o -n "$ESUDO" ] \
   && [ -e /sys/class/zram-control/hot_add ]; then
  ti_zn=$($ESUDO cat /sys/class/zram-control/hot_add 2>/dev/null)
  if [ -n "$ti_zn" ] && [ -e /sys/block/zram$ti_zn ]; then
    echo $(( ${TI_ZRAM_MB:-512} * 1024 * 1024 )) | $ESUDO tee /sys/block/zram$ti_zn/disksize >/dev/null
    if { $ESUDO mkswap /dev/zram$ti_zn || $ESUDO /sbin/mkswap /dev/zram$ti_zn; } >/dev/null 2>&1 \
       && { $ESUDO swapon -p 10 /dev/zram$ti_zn || $ESUDO /sbin/swapon -p 10 /dev/zram$ti_zn; } 2>/dev/null; then
      echo "zram$ti_zn: ${TI_ZRAM_MB:-512} MB for this session"
    else
      echo $ti_zn | $ESUDO tee /sys/class/zram-control/hot_remove >/dev/null; ti_zn=
      echo "extra zram not available: the first level may not fit in memory"
    fi
  else
    ti_zn=
  fi
  V=/proc/sys/vm
  ti_vm="$(cat $V/page-cluster) $(cat $V/swappiness) $(cat $V/min_free_kbytes) $(cat $V/vfs_cache_pressure)"
  echo 0 | $ESUDO tee $V/page-cluster >/dev/null; echo 100 | $ESUDO tee $V/swappiness >/dev/null
  [ "$(cat $V/min_free_kbytes)" -lt 16384 ] && echo 16384 | $ESUDO tee $V/min_free_kbytes >/dev/null
  echo 50 | $ESUDO tee $V/vfs_cache_pressure >/dev/null
fi
if [ "${TI_CLOCKS:-1}" = 1 ] && [ -f "$GAMEDIR/port_clocks.py" ] && command -v python3 >/dev/null; then
  $ESUDO python3 "$GAMEDIR/port_clocks.py" start && ti_clocks=1
  if [ "$ti_clocks" = 1 ]; then
    $ESUDO python3 "$GAMEDIR/port_clocks.py" guard $$ &
    ti_guard=$!
  fi
fi
export MALLOC_ARENA_MAX=2

'''

lines = s.split('\n')
# depois do cabeçalho "# PORTMASTER:" (linha 2) ou do shebang
at = 2 if len(lines) > 1 and lines[1].startswith('# PORTMASTER') else 1
lines[at:at] = ES.strip('\n').split('\n')
s = '\n'.join(lines)
mark = '# the 32-bit libraries first'
if mark not in s:
    sys.exit('marca do ua_host não encontrada')
s = s.replace(mark, SESSION.lstrip('\n') + mark, 1)
end = 'echo "game exited ($?)"\n'
if end not in s:
    sys.exit('marca do fim do jogo não encontrada')
s = s.replace(end, end + 'ti_restore\n', 1)
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('launcher ajustado')
