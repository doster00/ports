#!/usr/bin/env python3
"""Ajusta o launcher que `pmu port new` gera para o Souldiers (R36S, 1 GB). Idempotente. Base: tailsofiron/launcher-patch.py.
1. ES fechado durante o jogo, religado pelo systemd ao sair (arquivo souldiers/keepes o mantem aberto).
2. So com <= 1,1 GB: zram EXTRA da sessao (SO_ZRAM_MB, 512) e ajustes de vm, desfeitos ao sair.
3. port_clocks.py (do port Infernax de terceiros, via Olija/Tails of Iron). SO_CLOCKS=0 desliga.
uso: launcher-patch.py "<launcher>.sh"
"""
import sys

p = sys.argv[1]
s = open(p, encoding='utf-8').read()
if 'SO_DETACHED' in s:
    print('launcher já ajustado')
    sys.exit(0)

ES = r'''
# ---- O EmulationStation fecha durante o jogo (no R36S libera ~100-230 MB) e volta ao sair.
# Para mantê-lo aberto, crie um arquivo vazio chamado keepes em ports/souldiers/.
SO_SELF=$(readlink -f "$0")
if [ -z "${SO_DETACHED:-}" ] && [ ! -f "$(dirname "$SO_SELF")/souldiers/keepes" ] \
   && systemctl is-active --quiet emulationstation 2>/dev/null \
   && command -v systemd-run >/dev/null && sudo -n true 2>/dev/null; then
  exec sudo -n systemd-run --unit="souldiers-port" --collect --wait --quiet \
    --uid="$(id -un)" --gid="$(id -gn)" -p "ExecStopPost=+/bin/systemctl start emulationstation" \
    -E SO_DETACHED=1 -E HOME="$HOME" -E TERM="${TERM:-linux}" -E LANG="${LANG:-C.UTF-8}" \
    /bin/bash "$SO_SELF"
fi
if [ "${SO_DETACHED:-}" = 1 ] && systemctl is-active --quiet emulationstation 2>/dev/null; then
  sudo -n systemctl stop emulationstation
fi
'''

SESSION = r'''
# ---- Souldiers em 1 GB: zram extra desta sessão + vm + relógios, desfeitos ao sair (também se o jogo cair).
so_zn=; so_vm=; so_clocks=0; so_guard=
so_restore() {
  [ -n "$so_guard" ] && $ESUDO kill "$so_guard" 2>/dev/null; so_guard=
  [ "$so_clocks" = 1 ] && $ESUDO python3 "$GAMEDIR/port_clocks.py" restore; so_clocks=0
  if [ -n "$so_vm" ]; then
    set -- $so_vm
    echo $1 | $ESUDO tee /proc/sys/vm/page-cluster >/dev/null; echo $2 | $ESUDO tee /proc/sys/vm/swappiness >/dev/null
    echo $3 | $ESUDO tee /proc/sys/vm/min_free_kbytes >/dev/null; echo $4 | $ESUDO tee /proc/sys/vm/vfs_cache_pressure >/dev/null
    so_vm=
  fi
  if [ -n "$so_zn" ]; then
    $ESUDO swapoff /dev/zram$so_zn 2>/dev/null || $ESUDO /sbin/swapoff /dev/zram$so_zn 2>/dev/null
    echo $so_zn | $ESUDO tee /sys/class/zram-control/hot_remove >/dev/null && echo "zram$so_zn removed"
    so_zn=
  fi
}
trap 'so_restore; pmhwdec_restore; pm_message_end' EXIT
trap 'exit 143' TERM INT HUP
so_ram=$(awk '/MemTotal/{print int($2/1024)}' /proc/meminfo)
if [ "${so_ram:-0}" -le 1126 ] && [ "${SO_ZRAM_MB:-512}" -gt 0 ] && [ -w /sys/class/zram-control/hot_add -o -n "$ESUDO" ] \
   && [ -e /sys/class/zram-control/hot_add ]; then
  so_zn=$($ESUDO cat /sys/class/zram-control/hot_add 2>/dev/null)
  if [ -n "$so_zn" ] && [ -e /sys/block/zram$so_zn ]; then
    echo $(( ${SO_ZRAM_MB:-512} * 1024 * 1024 )) | $ESUDO tee /sys/block/zram$so_zn/disksize >/dev/null
    if { $ESUDO mkswap /dev/zram$so_zn || $ESUDO /sbin/mkswap /dev/zram$so_zn; } >/dev/null 2>&1 \
       && { $ESUDO swapon -p 10 /dev/zram$so_zn || $ESUDO /sbin/swapon -p 10 /dev/zram$so_zn; } 2>/dev/null; then
      echo "zram$so_zn: ${SO_ZRAM_MB:-512} MB for this session"
    else
      echo $so_zn | $ESUDO tee /sys/class/zram-control/hot_remove >/dev/null; so_zn=
      echo "extra zram not available: the first level may not fit in memory"
    fi
  else
    so_zn=
  fi
  V=/proc/sys/vm
  so_vm="$(cat $V/page-cluster) $(cat $V/swappiness) $(cat $V/min_free_kbytes) $(cat $V/vfs_cache_pressure)"
  echo 0 | $ESUDO tee $V/page-cluster >/dev/null; echo 100 | $ESUDO tee $V/swappiness >/dev/null
  [ "$(cat $V/min_free_kbytes)" -lt 16384 ] && echo 16384 | $ESUDO tee $V/min_free_kbytes >/dev/null
  echo 50 | $ESUDO tee $V/vfs_cache_pressure >/dev/null
fi
if [ "${SO_CLOCKS:-1}" = 1 ] && [ -f "$GAMEDIR/port_clocks.py" ] && command -v python3 >/dev/null; then
  $ESUDO python3 "$GAMEDIR/port_clocks.py" start && so_clocks=1
  if [ "$so_clocks" = 1 ]; then
    $ESUDO python3 "$GAMEDIR/port_clocks.py" guard $$ &
    so_guard=$!
  fi
fi
# ---- 23/12/2026: o ua_host escreve alfa 1 no shader de vídeo ao compilá-lo (UA_VIDEO_ALPHA; sem isso o vídeo de
# abertura fica branco). O cache de shaders de uma instalação anterior guarda o shader antigo: apagado uma vez.
if [ ! -f "$GAMEDIR/data/cache/.so-videoalpha1" ]; then
  rm -rf "$GAMEDIR/data/cache/UnityShaderCache"
  mkdir -p "$GAMEDIR/data/cache" && touch "$GAMEDIR/data/cache/.so-videoalpha1"
fi
# ---- 24/12/2026: quadros regulares (medido no R36S): a thread gráfica parava no eglSwapBuffers até a GPU acabar e os quadros alternavam
# 33/67 ms. Outra thread apresenta a imagem, as chamadas GL são gravadas e o JIT antecipado roda em thread própria. O port.env manda mais.
if [ "${so_ram:-0}" -le 1126 ]; then
  export UA_FRAME_LOCK=${UA_FRAME_LOCK-30} UA_PRESENT_THREAD=${UA_PRESENT_THREAD-1} UA_GL_REC=${UA_GL_REC-auto} UA_JIT_WARM_THREAD=${UA_JIT_WARM_THREAD-1}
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
s = s.replace(end, end + 'so_restore\n', 1)
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('launcher ajustado')
