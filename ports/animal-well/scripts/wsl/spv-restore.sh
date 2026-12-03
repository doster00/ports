#!/bin/bash
# Devolve os .spv traduzidos originais (guardados como .orig pelo spv-inline/spv-variant), exceto os listados em $@.
cd ~/sw/aw-spv
for f in *.spv.orig; do
  [ -e "$f" ] || continue; k=${f%.orig}; skip=0
  for x in "$@"; do [ "$k" = "$x.spv" ] && skip=1; done
  [ $skip = 1 ] && continue
  mv "$f" "$k" && echo "restaurado $k"
done
ls *.orig 2>/dev/null; ls | wc -l
