#!/bin/bash
title_rate() {
    LC_ALL=C awk '
        /scene -> 0x005 STAGE/ && !stage { stage=1; next }
        stage && /scene ->/ { exit }
        stage && /rate:/ && ++n>1 { total+=$3; count++; values=values " " $3 }
        END {
            if (!count) {
                print "sem amostras completas do titulo" > "/dev/stderr";
                exit 1;
            }
            printf "media %.2f (%d amostras):%s\n", total/count, count, values;
        }
    ' "$1"
}

if [ "${1:-}" = "--log" ]; then
    title_rate "${2:?informe o log}"
    exit $?
fi

run() {
    local description="$1"
    shift
    /tmp/vgxrun.sh 100 "$@" >/dev/null 2>&1
    printf '== %s: ' "$description"
    title_rate /tmp/vgxrun.log
}

run "padrao" X=0
run "metade da resolucao" GXV_RENDER_SIZE=320x264
run "sem vsync" GXV_VSYNC=0
run "metade + sem vsync" GXV_RENDER_SIZE=320x264 GXV_VSYNC=0
