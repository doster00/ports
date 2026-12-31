#!/bin/bash
L=~/mgv/runs/$1/log.txt
grep -a -i -E "window|present|acquire|crop" $L | grep -v "^BC_PRESENT_DRAWS\|NVN_PRESENT_UNMEASURED\|T2P_SLOW" | cut -c1-230 | sort | uniq -c | sort -rn | head -40
