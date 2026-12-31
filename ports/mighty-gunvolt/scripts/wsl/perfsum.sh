#!/bin/bash
L=~/mgv/runs/${1:-q34}/log.txt
grep -a -E '^NVN_PROFILE|^T2P_FRAME|^NVN_DRAW_PROGRAM_PROFILE|VmRSS|^T2_MEM|^MEM' $L | tail -${2:-14} | cut -c1-260
grep -a -o 'draws=[0-9]*' $L | tail -3
