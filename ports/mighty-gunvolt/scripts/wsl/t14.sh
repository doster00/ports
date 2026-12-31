#!/bin/bash
L=~/mgv/runs/${1:-q14}/log.txt
grep -a -n -E "draw=${2:-1104}([^0-9]|$)" $L | head -60 | cut -c1-320
