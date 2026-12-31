#!/bin/bash
L=~/mgv/runs/${1:-q18}/log.txt
grep -a -E 'MGV_BINARY|MGV_CONTROL|compute.only|COMPUTE_ONLY|SetShaders' $L | cut -c1-220 | sort | uniq -c | head -60
