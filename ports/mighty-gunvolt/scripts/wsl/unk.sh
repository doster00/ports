#!/bin/bash
L=~/mgv/runs/${1:-q18}/log.txt
grep -a -i -E 'unimpl|unknown|noop|stub|missing|ignored|unsupported' $L | sed -E 's/0x[0-9a-f]+/X/g' | sort | uniq -c | sort -rn | head -30
