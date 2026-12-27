#!/bin/bash
for T in aarch64-linux-gnu-gcc gcc; do echo "== $T"; python3 -c "
import json,sys
for r in json.load(open('$HOME/build/fzlinux-$T/compile_game.json')):
    if not r['ok']: print(r['source'], r['errors'][:2])"; done
