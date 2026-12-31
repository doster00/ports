#!/bin/bash
L=~/mgv/runs/$1/log.txt
grep -a -o -E "^[A-Z][A-Z0-9_]{3,}" $L | sort | uniq -c | sort -rn | head -60
