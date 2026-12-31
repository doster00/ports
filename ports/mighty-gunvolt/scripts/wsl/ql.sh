#!/bin/bash
# ql.sh <tag> <s> [VAR=..]: rodada rápida no qemu com as variáveis do lançador (console/defaults.env) e 16:9 com faixas.
T=$1; S=$2; shift 2
C=/mnt/d/Projetos/ports/mightygunvolt-nx/console
VARS=$(bash -c "set -a; . $C/defaults.env; env" | grep -E '^(T2_|BC_|COTM_|NG_|ZN_|ZERO_|MOMO_|EW_)' | grep -v -E '^EW_SHADER' | tr '\n' ' ')
bash /mnt/d/Projetos/ports/mightygunvolt-nx/scripts/wsl/q640.sh $T $S $VARS T2_SETTINGS_PATH=$C/NEXTOSSETTINGS.txt EW_QUIET=1 BC_SHADER_DUMP=0 COTM_COUNTER_CPU_TIME=1 COTM_FBO_REBIND_SKIP=1 T2_TEXTURE_BUDGET_MIB=384 "$@"
