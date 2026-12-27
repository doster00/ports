#!/bin/bash
source ~/gk/venv/bin/activate
G="$HOME/gk/okko/game/Okko The Exiled_Data/globalgamemanagers"
for a in androidUseSwappy androidDisplayOptions androidBlitType androidResizeableActivity; do
  echo "== $a"
  python /mnt/d/Projetos/ports/okko/scripts/ps-insert.py "$G" $a 3 2>&1 | grep -E "fim|FALHA|Width|Category|bundleVersion|novo|ultimos"
done
