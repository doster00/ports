#!/bin/bash
# f5-summary.sh RUN — resumo de uma execução (RSS, fim do log, tempos)
R=$HOME/work/psychonauts-nx/build/runs/$1
grep -E "Maximum resident|Elapsed" $R/time.txt
grep -oE "rss [0-9]+ MiB" $R/logs/psychonauts.log | sort -k2 -n | tail -1
grep -v "^  host\|cube variant\|stutter" $R/logs/psychonauts.log | tail -6 | cut -c1-220
grep -E "frame split|frame times" $R/logs/psychonauts.log | tail -2 | cut -c1-220
tail -3 $R/logs/stage.txt
