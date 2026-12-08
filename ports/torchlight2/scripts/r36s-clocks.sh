#!/bin/bash
# Fixa GPU/DDR do RK3326 (como o port do Infernax: GPU 520 MHz, DDR 666 MHz) e restaura. Uso: r36s-clocks.sh pin [gpu_hz] [ddr_hz] | restore
G=/sys/class/devfreq/ff400000.gpu; M=/sys/class/devfreq/dmc; S=/tmp/tl-clocks.saved
w() { echo $2 | sudo -n tee $1 >/dev/null; }
case $1 in
pin) [ -f $S ] || echo "$(cat $G/governor) $(cat $G/min_freq) $(cat $G/max_freq) $(cat $M/governor) $(cat $M/min_freq) $(cat $M/max_freq)" > $S
  g=${2:-520000000}; d=${3:-666000000}
  w $G/max_freq $g; w $G/min_freq $g; w $M/max_freq $d; w $M/min_freq $d
  echo "gpu $(cat $G/cur_freq) ddr $(cat $M/cur_freq)";;
restore) [ -f $S ] && { set -- $(cat $S); w $G/min_freq $2; w $G/max_freq $3; w $G/governor $1; w $M/min_freq $5; w $M/max_freq $6; w $M/governor $4; rm -f $S; }
  echo "gpu $(cat $G/governor) $(cat $G/min_freq)-$(cat $G/max_freq) ddr $(cat $M/governor) $(cat $M/min_freq)-$(cat $M/max_freq)";;
esac
