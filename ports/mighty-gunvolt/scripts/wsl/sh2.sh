#!/bin/bash
L=~/mgv/runs/${1:-q18}/log.txt
grep -a -i -E 'shader|program|glslc' $L | grep -a -v -E '^(MGV_BINARY|MGV_CONTROL|MOMO_PASS|GRAPHICS_ENTRY)' | sed -E 's/0x[0-9a-f]+/X/g' | sort | uniq -c | sort -rn | head -40 | cut -c1-250
