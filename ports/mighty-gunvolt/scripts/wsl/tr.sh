#!/bin/bash
L=~/mgv/runs/$1/log.txt
grep -a -E '^MOMO_CMD' $L | grep -n "SetRenderTargets" | tail -6
N=$(grep -a -E '^MOMO_CMD' $L | grep -n "SetRenderTargets" | tail -3 | head -1 | cut -d: -f1)
grep -a -E '^MOMO_CMD' $L | sed -n "$((N-3)),$((N+40))p" | cut -c1-200
