#!/bin/bash
# encerra o jogo de teste, religa o ES e mantem o volume em 0
gp() { ps -eo pid,args | awk '$0 ~ /unity6-gles3 \/roms\/ports/ && $0 !~ /awk/ {print $1}'; }
amixer -q sset Master 0
P=$(gp); [ -n "$P" ] && sudo -n kill -TERM $P; sleep 3
P=$(gp); [ -n "$P" ] && sudo -n kill -KILL $P; sleep 2
systemctl is-active --quiet emulationstation || sudo systemctl start emulationstation
for i in 1 2 3 4 5 6 7 8; do sleep 1; amixer -q sset Master 0; done
echo "ES: $(systemctl is-active emulationstation) vol: $(amixer sget Master | tail -1)"
