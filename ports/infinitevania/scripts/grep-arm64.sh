#!/bin/bash
cd ~/gk/portmaster-unity/docs
sed -n 1,60p mono-arm64.md | cut -c1-400
echo ====
grep -n -iE "faster|slower|speed|fps|%" mono-arm64.md | cut -c1-300 | head -30
echo ==== porting routes
grep -n -E "^\| \`(android|mono-arm64|il2cpp-arm64|apk)\`" porting.md | cut -c1-700
