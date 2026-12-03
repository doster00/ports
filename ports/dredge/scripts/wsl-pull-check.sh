#!/bin/bash
cd ~/gk/portmaster-unity || exit 1
git branch -vv | head; git remote -v | head -2
head -3 .git/FETCH_HEAD
for b in origin/main origin/master; do git rev-parse -q --verify $b >/dev/null && echo "$b: $(git log -1 --format='%h %ci' $b) novos=$(git rev-list --count HEAD..$b)"; done
