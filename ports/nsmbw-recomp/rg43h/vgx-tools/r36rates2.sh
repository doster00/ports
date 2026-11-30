#!/bin/bash
run() { local d="$1"; shift; /tmp/vgxrun.sh 75 "$@" >/dev/null 2>&1
  echo "== $d: $(awk '/scene -> 0x005 STAGE/{s=1} s && /rate:/{print $3}' /tmp/vgxrun.log | tail -6 | tr '\n' ' ')"; }
run "metade da resolucao" GXV_RENDER_SIZE=320x264
run "sem vsync" GXV_VSYNC=0
run "fila de 3" GXV_INFLIGHT=3
