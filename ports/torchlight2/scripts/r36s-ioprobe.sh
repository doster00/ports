#!/bin/bash
# Espera o tl-nvn e registra, a cada segundo, bytes lidos e arquivos abertos com a posição.
OUT=~/tl-test/io.txt; : > $OUT
for i in $(seq 1 60); do P=$(pgrep -f tl-test/tl-nvn | head -1); [ -n "$P" ] && break; sleep 0.5; done
for s in $(seq 1 14); do sleep 1; [ -d /proc/$P ] || break
  { echo "== ${s}s rchar=$(sudo -n awk '/^rchar/{print $2}' /proc/$P/io) anon=$(awk '/RssAnon/{print $2}' /proc/$P/status)"
    for fd in $(sudo -n ls /proc/$P/fd); do t=$(sudo -n readlink /proc/$P/fd/$fd); case "$t" in *romfs*) echo "$t pos=$(sudo -n awk '/pos/{print $2}' /proc/$P/fdinfo/$fd)";; esac; done; } >> $OUT
done
