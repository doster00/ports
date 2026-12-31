#!/bin/bash
# teste.sh LIMITE "roteiro inj.py" (no console): abre pelo lancador, injeta botoes, mede e fecha. Volume preso em 0. O ES volta pelo proprio lancador.
L=$1; R=$2; G=/roms/ports/mightygunvolt; W=/home/ark/mgvx; mkdir -p $W; rm -f $W/*; rm -rf /tmp/cotm-input-*; cp $G/port.env $W/port.env.antes 2>/dev/null
printf 'export COTM_INPUT_DIAGNOSTIC=1 BC_CAPTURE_FIRST=0 BC_CAPTURE_EVERY=600 EW_PULSE=1 %s\n' "$EXTRA" > $G/port.env
( while [ ! -e $W/done ]; do amixer -q sset Playback 0; sleep 0.5; done; for i in $(seq 20); do amixer -q sset Playback 0; sleep 0.5; done ) &
( while [ ! -e $W/done ]; do P=$(pgrep -f 'bin/mgv-nx$' | head -1); echo "$(date +%s) t=$(cat /sys/class/thermal/thermal_zone0/temp) cpu=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq) gpu=$(($(cat /sys/class/devfreq/ff400000.gpu/cur_freq)/1000000)) rss=$(awk '/VmRSS/{print int($2/1024)}' /proc/$P/status 2>/dev/null) mem=$(awk '/MemAvail/{print int($2/1024)}' /proc/meminfo) $(top -H -b -n1 -w 200 -p ${P:-1} | awk 'NR>7&&NR<13{printf "%s:%s ",$12,$9}')"; sleep 5; done > $W/mon.txt ) &
python3 $W/../mgvinj.py "$R" > $W/inj.txt 2>&1 &
( sleep $L; pkill -TERM -f 'bin/mgv-nx$'; sleep 6; pkill -KILL -f 'bin/mgv-nx$' ) &
bash /roms/ports/MightyGunvolt.sh > $W/launch.txt 2>&1; echo "lancador saiu $?" >> $W/launch.txt
if [ -f $W/port.env.antes ]; then cp $W/port.env.antes $G/port.env; else rm -f $G/port.env; fi
cp $G/log.txt $W/log.txt; touch $W/done; sleep 11
