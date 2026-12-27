#!/bin/bash
set -e
mkdir -p ~/work && cd ~/work
[ -d torchlight-recomp ] || git clone --recursive https://github.com/YaPeL/torchlight-recomp.git
cd torchlight-recomp && git log -1 --format='%h %ci' && ls && ls docs tools/deps patches 2>/dev/null | head -60
