#!/bin/bash
set -euo pipefail

port_dir=/roms/ports/infernax
run_dir="$port_dir/captures/$(date -u +%Y%m%dT%H%M%SZ)"
restart_es=0
pid=""

restore() {
    status=$?
    trap - EXIT
    if [[ -n "$pid" ]] && kill -0 "$pid" 2>/dev/null; then
        kill "$pid" || true
        wait "$pid" || true
    fi
    if (( restart_es )); then
        if ! sudo -n systemctl start emulationstation; then
            echo "ERRO: não foi possível iniciar o EmulationStation." >&2
            status=1
        else
            sleep 3
            if ! amixer -q sset Master 30% && ! amixer -q sset Playback 30%; then
                echo "ERRO: não foi possível restaurar o volume a 30%." >&2
                status=1
            fi
        fi
    fi
    exit "$status"
}
trap restore EXIT

model=$(tr -d '\000' </proc/device-tree/model)
if [[ "$model" != "AISLPC RG43H Pro" ]]; then
    echo "Console inesperado: $model" >&2
    exit 1
fi
if ! systemctl is-active --quiet emulationstation; then
    echo "EmulationStation não está ativo; não vou alterar o estado do console." >&2
    exit 1
fi
test -f "$port_dir/bin/infernax-nvn"
test -f "$port_dir/nvn/patched/main.patched.bin"
test -d "$port_dir/nvn/spv"
test -f "$port_dir/gamedata/romfs/Data/data.unity3d"
mkdir -p "$run_dir" "$run_dir/saves"
free -m >"$run_dir/memory-before.txt"

restart_es=1
sudo -n systemctl stop emulationstation
export DM_DBG=1 DM_VK_POOL=0 DM_AUDIO=1
if [[ -n "${INFERNAX_TEST_OPMODE:-}" ]]; then export DM_OPMODE="$INFERNAX_TEST_OPMODE"; fi
export DM_SAVE="${INFERNAX_TEST_SAVE_DIR:-$run_dir/saves}"
mkdir -p "$DM_SAVE"
timeout -k 5 180 bash /roms/ports/Infernax.sh >"$run_dir/timeout.log" 2>&1 &
pid=$!

capture() {
    name=$1
    if sudo -n ffmpeg -loglevel error -y -f kmsgrab -i - \
        -vf hwdownload,format=bgra -frames:v 1 -f rawvideo -pix_fmt rgb24 \
        "$run_dir/$name.rgb"; then
        wc -c "$run_dir/$name.rgb"
    else
        echo "Falha na captura KMS: $name" >&2
    fi
}

sleep 25
if kill -0 "$pid" 2>/dev/null; then capture first; fi
sleep 35
if kill -0 "$pid" 2>/dev/null; then
    capture second
    ps -o pid,ppid,comm,rss,vsz --ppid "$pid" >"$run_dir/process-memory.txt"
fi
if [[ "${INFERNAX_TEST_ADVANCE:-0}" == "1" ]] && kill -0 "$pid" 2>/dev/null; then
    python3 /tmp/infernax-pad-20261205.py a:0.4
    sleep 12
    if kill -0 "$pid" 2>/dev/null; then capture third; fi
fi
if [[ "${INFERNAX_TEST_CONTINUE:-0}" == "1" ]] && kill -0 "$pid" 2>/dev/null; then
    python3 /tmp/infernax-pad-20261205.py a:0.4
    sleep 12
    if kill -0 "$pid" 2>/dev/null; then capture fourth; fi
fi
if [[ "${INFERNAX_TEST_START:-0}" == "1" ]] && kill -0 "$pid" 2>/dev/null; then
    python3 /tmp/infernax-pad-20261205.py a:0.4
    sleep 12
    if kill -0 "$pid" 2>/dev/null; then capture fifth; fi
fi
if [[ "${INFERNAX_TEST_NAME_NAV:-0}" == "1" ]] && kill -0 "$pid" 2>/dev/null; then
    python3 /tmp/infernax-pad-20261205.py walk-down:0.16 walk-down:0.16 walk-down:0.16 walk-down:0.16 walk-right:0.16
    sleep 2
    if kill -0 "$pid" 2>/dev/null; then capture sixth; fi
fi
if [[ "${INFERNAX_TEST_NAME_ACCEPT:-0}" == "1" ]] && kill -0 "$pid" 2>/dev/null; then
    python3 /tmp/infernax-pad-20261205.py start:0.4
    sleep 1
    python3 /tmp/infernax-pad-20261205.py a:0.4
    sleep 12
    if kill -0 "$pid" 2>/dev/null; then capture seventh; fi
fi
if [[ "${INFERNAX_TEST_DIFFICULTY_ACCEPT:-0}" == "1" ]] && kill -0 "$pid" 2>/dev/null; then
    python3 /tmp/infernax-pad-20261205.py a:0.4
    sleep 12
    if kill -0 "$pid" 2>/dev/null; then capture eighth; fi
fi
if [[ "${INFERNAX_TEST_STORY_ADVANCE:-0}" == "1" ]] && kill -0 "$pid" 2>/dev/null; then
    for step in one two three four; do
        if ! kill -0 "$pid" 2>/dev/null; then break; fi
        python3 /tmp/infernax-pad-20261205.py a:0.4
        sleep 4
        if kill -0 "$pid" 2>/dev/null; then capture "story-$step"; fi
    done
fi
if [[ "${INFERNAX_TEST_MOVE:-0}" == "1" ]] && kill -0 "$pid" 2>/dev/null; then
    python3 /tmp/infernax-pad-20261205.py walk-left:0.8
    sleep 4
    if kill -0 "$pid" 2>/dev/null; then capture eleventh; fi
fi
if [[ "${INFERNAX_TEST_COLLECT:-0}" == "1" ]] && kill -0 "$pid" 2>/dev/null; then
    game_pid=$(ps -o pid= --ppid "$pid" | awk 'NF { print $1; exit }')
    if [[ ! "$game_pid" =~ ^[0-9]+$ ]]; then
        echo "Não consegui identificar o PID do jogo para coletar telemetria." >&2
        exit 1
    fi
    if [[ -n "${INFERNAX_TEST_OPMODE:-}" ]]; then
        opmode_label="$INFERNAX_TEST_OPMODE (explicit override)"
    else
        opmode_label="0 (launcher default)"
    fi
    python3 /tmp/infernax-handheld.py collect --pid "$game_pid" --seconds 45 --interval 1 \
        --scene "${INFERNAX_TEST_SCENE:-Menu/start flow; gameplay not visually verified}" \
        --config "DroidPlay NVN-Vulkan; DM_OPMODE=$opmode_label; URP m_RenderScale=${INFERNAX_TEST_RENDER_SCALE:-not recorded}; swapchain=1920x1080" \
        --out "$run_dir/telemetry"
fi
sleep 25
status=0
wait "$pid" || status=$?
pid=""
printf 'timeout_exit_status=%s\n' "$status"
cp "$port_dir/log.txt" "$run_dir/launcher.log"
tail -n 40 "$run_dir/launcher.log"
