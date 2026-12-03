#!/bin/bash
cd ~/gk/portmaster-unity/docs
grep -n -iE "swappy" *.md | cut -c1-1200 | head -12
echo =====
sed -n 111p runtime.md | cut -c1-3500
