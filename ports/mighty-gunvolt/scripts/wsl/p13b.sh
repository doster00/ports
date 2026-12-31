#!/bin/bash
L=~/mgv/runs/${1:-q13}/log.txt
grep -a -E 'MOMO_PASS' $L | grep -a -E "draw=(${2:-1102|1103|1104|1105|1106|1107})( |$)" | cut -c1-300
