#!/bin/bash
# Clone parcial do DroidPlay Core (MIT) no commit registrado; só árvore, sem blobs.
set -e
mkdir -p ~/sw && cd ~/sw
rm -rf droidplay-core
git clone -q --filter=blob:none --no-checkout https://github.com/enjoyerofslop/droidplay-core.git
cd droidplay-core
git log -1 --format='%H %cd' f9c4792d9a86ba67381562739c069f40d037943f
git ls-tree -r -l f9c4792d9a86ba67381562739c069f40d037943f > ~/sw/droidplay-tree.txt
wc -l ~/sw/droidplay-tree.txt
awk '{s[$4 ~ /\// ? substr($5,1,index($5"/","/")-1) : $5]+=$4} END{for(k in s) printf "%10.1f MB %s\n", s[k]/1e6, k}' ~/sw/droidplay-tree.txt | sort -rn | head -20
