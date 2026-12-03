#!/bin/bash
# RG43H: para o ES, roda o dmhost com imagem (VK_KHR_display) por $2 s e captura a tela (kmsgrab) nos segundos listados em $3; religa o ES (volume 30%).
# $1 = demo (autoteste + demo NVN) | game (Animal Well). Logs em ~/aw-switch/vk-<modo>.log, capturas em ~/aw-switch/shot-<modo>-<s>.rgb
MODE=${1:-demo}; T=${2:-40}; SHOTS=${3:-"10 25"}
D=~/aw-switch; cd $D; mkdir -p save
sudo systemctl stop emulationstation; sleep 2
if [ "$MODE" = demo ]; then
  DM_DBG=1 DM_NVN_DEMO=600 setsid ./dmhost-vk ~/dmtest/patched main > vk-$MODE.log 2>&1 < /dev/null &
else
  # DM_VK_POOL=0: sem nullDescriptor (VK_EXT_robustness2); com ele o compilador da libmali g29p1 cai (SIGSEGV 0x44) em pipelines com textureSize
  mkdir -p $D/cache $D/dump; DM_DUMP_DIR=$D/dump DM_AUDIO=${DM_AUDIO:-1} DM_VK_POOL=${DM_VK_POOL:-0} DM_PIPELINE_CACHE=$D/cache/pipeline.cache DM_SAVE=$D/save DM_SPV_DIR=${DM_SPV_DIR:-$D/spv} setsid ./dmhost-vk patched > vk-$MODE.log 2>&1 < /dev/null &
fi
P=$!; t=0; : > vk-$MODE.rss
while [ $t -lt $T ] && [ -d /proc/$P ]; do
  sleep 1; t=$((t+1))
  for s in $SHOTS; do [ $t = $s ] && sudo ffmpeg -loglevel error -y -f kmsgrab -i - -vf hwdownload,format=bgra -frames:v 1 -f rawvideo -pix_fmt rgba shot-$MODE-$s.rgba; done
  [ $((t % 5)) = 0 ] && echo "${t}s rss_kb=$(awk '/VmRSS/{print $2}' /proc/$P/status 2>/dev/null)" >> vk-$MODE.rss
done
if [ -d /proc/$P ]; then kill -TERM $P; sleep 3; kill -KILL $P 2>/dev/null; echo "encerrado por tempo ($t s)" >> vk-$MODE.rss; else wait $P; echo "saiu rc=$? em $t s" >> vk-$MODE.rss; fi
sudo systemctl start emulationstation
sleep 4; amixer -q sset Master 30% 2>/dev/null || amixer -q sset Playback 30% 2>/dev/null; sleep 3; amixer -q sset Master 30% 2>/dev/null || amixer -q sset Playback 30% 2>/dev/null
