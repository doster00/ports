#!/usr/bin/env bash
set -eu

if [ "$#" -ne 2 ] || [ ! -x "$1" ] || [ ! -f "$2/default.xex" ] ||
   [ ! -f "$2/default.xexp" ] || [ ! -f "$2/Data/pack0.dzip" ]; then
  echo "Uso: $0 <executável Vulkan> <pasta assets>" >&2
  exit 2
fi

binary=$(realpath -- "$1")
assets=$(realpath -- "$2")
run=$(mktemp -d "$HOME/tw2de-vulkan.XXXXXX")
printf 'Relatório: %s\n' "$run"
cd "$run"
sha256sum "$binary" > binary.sha256
ldd "$binary" > libraries.txt 2>&1
if grep -q 'not found' libraries.txt; then
  cat libraries.txt >&2
  exit 1
fi
df -k /tmp > tmp-before.txt
free -k > memory-with-es.txt
restore_es=0
restore() {
  if [ "$restore_es" -eq 1 ]; then
    sleep 5
    sudo -n systemctl start emulationstation
    sleep 3
    amixer -q sset Master 30% || amixer -q sset Playback 30%
  fi
}
trap restore EXIT
trap 'exit 130' INT
trap 'exit 143' TERM HUP
if [ "${W2_VK_DEVICE_ONLY:-0}" != 1 ] && systemctl is-active --quiet emulationstation; then
  restore_es=1
  sudo -n systemctl stop emulationstation
  # Give the outgoing DRM client time to release the display plane.
  sleep 5
fi
free -k > memory-before.txt
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
ulimit -c 0

set +e
python3 - "$binary" \
  --tw2de_renderer renut --game_data_root "$assets" --update_data_root "$assets" --user_data_root "$run/user" \
  --cache_root "$run/cache" --vfs_path_index "$run/vfs-index.bin" \
  --log_file "$run/game.log" --log_diagnostics > boot.log 2>&1 <<'PY'
import os
from pathlib import Path
import signal
import subprocess
import sys
import time

started = time.monotonic()
default_seconds = 25 if os.environ.get("W2_VK_DEVICE_ONLY") == "1" else 120
deadline = started + int(os.environ.get("W2_VK_TEST_SECONDS", default_seconds))
timed_out = False
with subprocess.Popen(sys.argv[1:], stdin=subprocess.DEVNULL) as child, open(
    "memory-samples.tsv", "w", buffering=1
) as samples:
    print("seconds\tRSS_KiB\tRSS_anon_KiB\tRSS_file_KiB\tVmSwap_KiB\tMemAvailable_KiB\tSwapFree_KiB", file=samples)
    status_path = Path(f"/proc/{child.pid}/status")
    while True:
        pid, status, usage = os.wait4(child.pid, os.WNOHANG)
        if pid:
            break

        now = time.monotonic()
        if now >= deadline and not timed_out:
            timed_out = True
            child.send_signal(signal.SIGTERM)
        elif now >= deadline + 5:
            child.send_signal(signal.SIGKILL)

        try:
            fields = dict(line.split(":", 1) for line in
                          (status_path.read_text() + Path("/proc/meminfo").read_text()).splitlines())
        except FileNotFoundError:
            continue
        keys = ("VmRSS", "RssAnon", "RssFile", "VmSwap", "MemAvailable", "SwapFree")
        values = [fields[key].split()[0] if key in fields else "" for key in keys]
        print(f"{now - started:.3f}", *values, sep="\t", file=samples)
        time.sleep(0.25)

    child.returncode = os.waitstatus_to_exitcode(status)

print("Peak game RSS (KiB):", usage.ru_maxrss)
print("Exit status:", child.returncode)
print("Timed out:", timed_out)
sys.exit(124 if timed_out else (child.returncode if child.returncode >= 0 else 128 - child.returncode))
PY
result=$?
set -e
free -k > memory-after.txt
if [ -f game.log ]; then tail -45 game.log; fi
tail -24 boot.log
exit "$result"
