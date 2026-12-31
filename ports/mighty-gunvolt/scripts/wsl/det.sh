#!/bin/bash
L=~/mgv/runs/$1/log.txt
grep -a -E "^(BC_PRESENT_DRAWS|NVN_PRESENT_PIXELS|CRITICAL|NVN_GAME_DRAW|BC_FIRST_DRAW|EW_UBO_PROGRAM|NVN_LC2_PROGRAM_REAL)" $L | head -40 | cut -c1-250
echo ---; grep -a "^IPC handle" $L | awk '{print $3,$5}' | sort | uniq -c | sort -rn | head
