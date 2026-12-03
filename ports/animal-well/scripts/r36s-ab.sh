#!/bin/bash
# R36S: rodada de $1 s (padrão 60) do Animal Well com imagem; GPU_MAX=<Hz> só durante a rodada (restaura depois); demais VAR=valor no ambiente.
# Resumo: q/s mostrados (últimas janelas do front), quadro p50 do NVN, temperatura máxima, GPU cur.
T=${1:-60}; D=~/aw-switch; G=/sys/class/devfreq/ff400000.gpu
if pgrep -f "dmhost patched" >/dev/null; then echo "o jogo está aberto (menu): feche antes do teste"; exit 3; fi
OLDMAX=$(cat $G/max_freq)
[ -n "$GPU_MAX" ] && echo $GPU_MAX | sudo -n tee $G/max_freq >/dev/null
echo "gpu max=$(cat $G/max_freq)"
( tmax=0; while sleep 5; do t=$(cat /sys/class/thermal/thermal_zone0/temp); [ $t -gt $tmax ] && tmax=$t; echo "$tmax $(cat $G/cur_freq)" > $D/ab-temp; done ) & W=$!
bash $D/r36s-vk.sh $T ""
kill $W; echo $OLDMAX | sudo -n tee $G/max_freq >/dev/null
echo "gpu max restaurado=$(cat $G/max_freq); temp max/gpu cur: $(cat $D/ab-temp)"
grep "\[front\] .* quadros mostrados" $D/run.log | tail -3 | sed 's/.*mostrados em/em/; s/, jogo.*por quadro:/;/'
grep "timing up to frame" $D/run.log | tail -2 | sed 's/.*timing up to frame/frame/; s/; frame work.*//'
grep -E "RED|FATAL|CRASH" $D/run.log | grep -v shaderDrawParameters | head -3
