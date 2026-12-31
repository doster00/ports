#!/bin/bash
grep -a '^MGV_REC' ~/mgv/runs/${1:-q16}/log.txt | awk '{print $4}' | sort | uniq -c | sort -rn
