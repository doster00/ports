#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
pm=${PMUNITY:-"$HOME/gk/portmaster-unity"}
python=${PYTHON:-"$HOME/gk/venv/bin/python"}
donors=$(cd "${DONORS:?Defina DONORS para a pasta do doador Unity 2017.4.27f1 Mono ARMv7}" && pwd)
pmu=${PMU_DIR:-"$pm/tools/port/out/pmu"}

export PYTHONPATH="$pm/convert${PYTHONPATH:+:$PYTHONPATH}"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
"$python" -m pmunity player donor 2017.4.27f1 "$work/player" \
    --apk "$donors/donor-2017.4.27f1-mono-armv7.apk"
"$python" -m pmunity port new enterthegungeon --config "$here/port.toml" \
    --out "$work/port" --player "$work/player"
work_port="$work/port"
install -m 644 "$here/Enter the Gungeon.sh" "$work_port/"
install -m 644 "$here/enterthegungeon.ini" "$work_port/enterthegungeon/"
bash -n "$work_port/Enter the Gungeon.sh"
"$python" -m pmunity port package "$work_port" --runtime "$pm" --donors "$donors" --pmu "$pmu" --out "${1:-$here/out}"
