#!/bin/bash
L=~/mgv/runs/${1:-q13}/log.txt
grep -a -E 'PASS|FBO|TARGET' $L | head -${2:-40} | cut -c1-260
