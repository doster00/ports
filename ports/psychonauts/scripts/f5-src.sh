#!/bin/bash
# f5-src.sh FUNC — mostra onde a função traduzida está e o trecho com exit(97)
cd ~/work/psychonauts-nx/build
P=cache/manifest-validation/cpp-auto-1648-profile-f1ab77e6688843bfb88b35c6
f=$(grep -l "auto_$1" $P/*.c 2>/dev/null | head -5); echo "$f"
for x in $f; do grep -n "exit(97\|auto_$1" $x | head -8; done
