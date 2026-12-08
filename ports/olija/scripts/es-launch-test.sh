#!/bin/bash
# Lança o Olija.sh de dentro do cgroup do EmulationStation (como o menu faz) e confere: ES para, jogo roda no
# serviço olija-port, e ao fechar o jogo o ES volta sozinho (ExecStopPost). Sem zram extra. Uso: es-launch-test.sh <seg_até_fechar>
T=${1:-150}; O=/tmp/olija-es; rm -rf $O; mkdir -p $O
VOL=$(amixer sget Playback 2>/dev/null | grep -o '[0-9]*%' | head -1); amixer -q sset Playback 0%
echo "vol antes $VOL" > $O/info.txt
sudo sh -c "echo \$\$ > /sys/fs/cgroup/system.slice/emulationstation.service/cgroup.procs; exec sudo -u ark -H env TERM=linux setsid bash /roms/ports/Olija.sh </dev/null >$O/launch.log 2>&1" &
st() { echo "$1s es=$(systemctl is-active emulationstation) unit=$(systemctl is-active olija-port 2>/dev/null) ua=$(pgrep -x ua_host) avail=$(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo) swap=$(awk '/SwapTotal/{t=$2}/SwapFree/{f=$2}END{print int((t-f)/1024)}' /proc/meminfo)" >> $O/info.txt; }
for i in $(seq 1 $((T/5))); do sleep 5; st $((i*5)); done
p=$(pgrep -x ua_host); [ -n "$p" ] && kill $p
for i in 1 2 3 4 5 6; do sleep 5; st fim+$((i*5)); done
cat /tmp/olija-es.txt >> $O/info.txt 2>/dev/null
journalctl -u olija-port --no-pager -n 15 >> $O/info.txt 2>&1
sleep 4; amixer -q sset Playback ${VOL:-30%}; echo "vol depois $(amixer sget Playback | grep -o '[0-9]*%' | head -1)" >> $O/info.txt
echo fim >> $O/info.txt
