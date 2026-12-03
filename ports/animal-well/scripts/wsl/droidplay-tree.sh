#!/bin/bash
set -e
cd ~/sw/droidplay-core
C=f9c4792d9a86ba67381562739c069f40d037943f
git ls-tree -r --name-only $C > ~/sw/droidplay-tree.txt
wc -l < ~/sw/droidplay-tree.txt
cut -d/ -f1-2 ~/sw/droidplay-tree.txt | sort | uniq -c | sort -rn | head -40
grep -E '^dm/android/[^/]+$' ~/sw/droidplay-tree.txt
