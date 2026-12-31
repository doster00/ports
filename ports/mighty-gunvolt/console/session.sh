#!/bin/bash
# session.sh start|stop (root): zram extra só durante a sessão, para consoles com menos de 1,5 GB. Guarda o que mudou e desfaz.
PATH=$PATH:/usr/sbin:/sbin  # mkswap e swapon ficam aqui
S=/run/mightygunvolt-session
case "$1" in
start)
  [ -e $S ] && bash "$0" stop
  [ "$(awk '/MemTotal/{print $2}' /proc/meminfo)" -gt 1500000 ] && exit 0
  [ -e /sys/class/zram-control/hot_add ] || exit 0
  N=$(cat /sys/class/zram-control/hot_add) || exit 0
  echo "$N $(cat /proc/sys/vm/swappiness) $(cat /proc/sys/vm/page-cluster)" > $S
  echo $((768*1024*1024)) > /sys/block/zram$N/disksize
  mkswap /dev/zram$N >/dev/null && swapon -p 10 /dev/zram$N && { echo 100 > /proc/sys/vm/swappiness; echo 0 > /proc/sys/vm/page-cluster; } ;;
stop)
  [ -e $S ] || exit 0
  read -r N SW PC < $S
  for _ in 1 2 3 4 5; do pgrep -f 'bin/mgv-nx$' >/dev/null || break; sleep 1; done
  echo "$SW" > /proc/sys/vm/swappiness; echo "$PC" > /proc/sys/vm/page-cluster
  # Logo depois do swapoff o udev ainda segura o dispositivo ("Device or resource busy"): insiste por até 10 s.
  # Se não conseguir, $S fica e a próxima chamada (ExecStopPost ou a próxima partida) tenta de novo.
  for _ in $(seq 20); do
    grep -q "^/dev/zram$N " /proc/swaps && swapoff /dev/zram$N 2>/dev/null
    [ -e /sys/block/zram$N ] || { rm -f $S; break; }
    { echo "$N" > /sys/class/zram-control/hot_remove; } 2>/dev/null && { rm -f $S; break; }
    sleep 0.5
  done
  [ -e $S ] && echo "session: zram$N ainda ocupado" ;;
esac
exit 0
