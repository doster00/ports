#!/bin/bash
L=~/mgv/runs/$1/log.txt
grep -a -E "^(NVN_TEXTURE_REAL|T2_TEXTURE_BUDGET|NVN_MEMORY_POOL_BOUND|PIPI_TEXTURE_BUILDER)" $L | head -30 | cut -c1-230
echo ---; awk '/frame=30 /,/frame=31 /' $L | cut -c1-200 | head -60
