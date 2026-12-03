#!/bin/bash
# RG43H: uma rodada de 50 s do jogo com as variáveis de ambiente dadas (ex.: DM_VK_BILINEAR=0) e o resumo de desempenho.
# Uso: perf-ab.sh "<rótulo>" [VAR=valor ...]
L=$1; shift; cd ~/aw-switch
env "$@" bash aw-switch-vk.sh game 50 "99" >/dev/null 2>&1
echo "== $L ($*)"
grep -E "GPU busy" vk-game.log | tail -2 | sed -E 's/.*GPU busy ([0-9.]+) ms per frame.*/  GPU busy \1 ms\/quadro/'
grep -E "\[nvn\] timing up to" vk-game.log | tail -1 | sed -E 's/.*frame time p50 ([0-9.]+).*NVN submit\+present p50 ([0-9.]+).*GPU p50 ([0-9.]+).*/  quadro p50 \1 ms, submit+present \2, GPU \3/'
grep -E "front\] [0-9]+ quadros" vk-game.log | tail -1 | sed 's/.*front\]/ /'
grep -c CRASH vk-game.log | sed 's/^/  quedas: /'
