#!/bin/bash
# Minishoot' Adventures (Switch 1.0.6) via host DroidPlay NVN->Vulkan, RG43H (dArkOS). Port: doster00.
# Dados do jogo vêm da cópia do usuário (romfs/nvn) e nunca são distribuídos.
# Fecha o EmulationStation durante o jogo (o jogo usa ~1,7 GB) e o religa ao sair. Arquivo "keepes" na pasta mantém o ES.
SELF=$(readlink -f "$0")
PD="$(dirname "$SELF")/minishootadventure"
if [ -z "${PORT_DETACHED:-}" ] && [ ! -f "$PD/keepes" ] \
   && systemctl is-active --quiet emulationstation 2>/dev/null \
   && command -v systemd-run >/dev/null && sudo -n true 2>/dev/null; then
  exec sudo -n systemd-run --unit="minishootadventure-port" --collect --wait --quiet \
    --uid="$(id -un)" --gid="$(id -gn)" -p "ExecStopPost=+-/usr/local/bin/perfoc off" -p "ExecStopPost=+-/usr/local/bin/perfnorm" \
    -p "ExecStopPost=+-/bin/sh -c 'echo 2016000 > /sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq; echo 900000000 > /sys/class/devfreq/ff320000.gpu/max_freq'" \
    -p "ExecStopPost=+/bin/systemctl start emulationstation" \
    -E PORT_DETACHED=1 -E HOME="$HOME" -E TERM="${TERM:-linux}" -E LANG="${LANG:-C.UTF-8}" /bin/bash "$SELF"
fi
if [ "${PORT_DETACHED:-}" = 1 ] && systemctl is-active --quiet emulationstation 2>/dev/null; then
  sudo -n systemctl stop emulationstation
fi

cd "$PD" || exit 1
mv -f log.txt log.prev.txt 2>/dev/null
exec > log.txt 2>&1
echo "inicio $(date) host=$(sha256sum bin/ms-nvn | cut -c1-8) main=$(sha256sum nvn/patched/main.patched.bin | cut -c1-8)"

# Memória: o dArkOS do RG43H já usa swappiness=100 e page-cluster=0 (sysctl.d); só limpa o cache de páginas.
sync; echo 3 | sudo -n tee /proc/sys/vm/drop_caches >/dev/null
[ -f port.env ] && . ./port.env
# perfoc sobe GPU a 1 GHz e os limites térmicos para 83/93 °C: o RG43H chegou a 88 °C. Só com PERFOC=1 (port.env).
# Na saída (normal ou queda) volta ao modo normal do dArkOS: perfoc off + perfnorm (ondemand).
# Tetos de clock contra calor (port.env): CPU_MAX em kHz (ex.: 1608000), GPU_MAX em Hz (ex.: 700000000). Vazios = sem teto.
CPUF=/sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq; GPUF=/sys/class/devfreq/ff320000.gpu/max_freq
CPU0=$(cat $CPUF 2>/dev/null); GPU0=$(cat $GPUF 2>/dev/null)
restore_perf() {
  [ "${PERFOC:-0}" = 1 ] && sudo -n perfoc off >/dev/null 2>&1
  command -v perfnorm >/dev/null && sudo -n perfnorm >/dev/null 2>&1
  [ -n "$CPU0" ] && echo "$CPU0" | sudo -n tee $CPUF >/dev/null 2>&1
  [ -n "$GPU0" ] && echo "$GPU0" | sudo -n tee $GPUF >/dev/null 2>&1
}
trap restore_perf EXIT
[ "${PERFOC:-0}" = 1 ] && command -v perfoc >/dev/null && sudo -n perfoc on >/dev/null 2>&1
# padrão medido na fase (15/12): 30 fps estáveis, 74–78 °C em 6 min. CPU_MAX=0/GPU_MAX=0 no port.env tiram o teto.
CPU_MAX=${CPU_MAX-1608000}; GPU_MAX=${GPU_MAX-700000000}; [ "$CPU_MAX" = 0 ] && CPU_MAX=; [ "$GPU_MAX" = 0 ] && GPU_MAX=
[ -n "${CPU_MAX:-}" ] && echo "$CPU_MAX" | sudo -n tee $CPUF >/dev/null
[ -n "${GPU_MAX:-}" ] && echo "$GPU_MAX" | sudo -n tee $GPUF >/dev/null
echo "clocks: cpu_max=$(cat $CPUF) gpu_max=$(cat $GPUF) perfoc=${PERFOC:-0}"

# exFAT não guarda +x: copia o host para /tmp.
cp bin/ms-nvn /tmp/ms-nvn && chmod +x /tmp/ms-nvn
mkdir -p saves
export MALLOC_ARENA_MAX=2 DM_ROMFS="$PD/romfs" DM_SAVE="$PD/saves" DM_SPV_DIR="$PD/spv" DM_VK_POOL=0
# SG_STAGES=0: libmali cai com shaders de subgrupo. OPMODE=1: modo dock = render 960x540 (main com patch dos MOVZ).
export DM_VK_SG_STAGES=0 DM_OPMODE=1 DM_AUDIO=${DM_AUDIO:-1}
# memória da GPU (15/12/2026, experiments/2026-12-15-rg43h-vkmemlog): atlas 2048² e maiores vão à GPU com metade do lado (RGBA8 convertido de BC);
# staging sem pool fixo de 128 MB. Sem isso o New Game cai por OOM aos ~190 s.
export DM_TEX_HALF_MIN=${DM_TEX_HALF_MIN:-4194304} DM_TEX_SHIFT=${DM_TEX_SHIFT:-1} DM_VK_STG_POOL=${DM_VK_STG_POOL:-0}
# arena do host (83356e33, src/host-patches/arena-idle-trim.diff): blocos de 4 MB e os ociosos liberados; −96 MB de GPU.
export DM_VK_ARENA_BLOCK_KB=${DM_VK_ARENA_BLOCK_KB:-4096} DM_VK_ARENA_IDLE=${DM_VK_ARENA_IDLE:-300}
[ -f port.env ] && . ./port.env
ulimit -c 0
/tmp/ms-nvn "$PD/nvn/patched"
echo "PORT_EXIT=$? $(date)"
echo "temp_final=$(cat /sys/class/thermal/thermal_zone0/temp)"
