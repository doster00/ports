#!/bin/bash
# qi.sh <tag> <s> "<roteiro inj.py>" [VAR=..]: ql.sh com injeção de botões.
T=$1; S=$2; R=$3; shift 3
rm -rf /tmp/cotm-input-*
python3 /mnt/d/Projetos/ports/mightygunvolt-nx/scripts/wsl/inj.py "$R" > /tmp/inj-$T.txt 2>&1 &
bash /mnt/d/Projetos/ports/mightygunvolt-nx/scripts/wsl/ql.sh $T $S COTM_INPUT_DIAGNOSTIC=1 "$@"
cat /tmp/inj-$T.txt; grep -a -E 'HID_DIAGNOSTIC' ~/mgv/runs/$T/log.txt | head -5 | cut -c1-200
