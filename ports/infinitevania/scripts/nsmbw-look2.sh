#!/bin/bash
cd ~/nsmbw/base 2>/dev/null && pwd && ls | head -20
for f in LICENSE LICENSE.md LICENSE.txt COPYING; do [ -f "$f" ] && { echo "== $f"; head -8 "$f"; }; done
for f in README.md README; do [ -f "$f" ] && grep -n -iE "distribut|own copy|legal|disc|iso|not include|build|nintendo|ship" "$f" | head -25; done
ls projects/nsmbw 2>/dev/null | head
[ -f projects/nsmbw/README.md ] && grep -n -iE "distribut|own copy|legal|disc|iso|build|ship" projects/nsmbw/README.md | head -15
git -C ~/nsmbw/base remote -v 2>/dev/null | head -2
