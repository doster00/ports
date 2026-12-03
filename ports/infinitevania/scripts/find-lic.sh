#!/bin/bash
ls ~/.nuget/packages/mono.cecil/0.11.6/ 2>/dev/null
ls ~/.nuget/packages/ | grep -i -E "runtime.linux-arm64|microsoft.netcore.app.runtime" | head
find ~/.nuget/packages/microsoft.netcore.app.runtime.linux-arm64 -maxdepth 3 -iname "*LICENSE*" -o -maxdepth 3 -iname "THIRD-PARTY*" 2>/dev/null | head
cd ~/gk/portmaster-unity
grep -rn -i "LICENSE.asmpatch\|LICENSE.mono.cecil\|cecil.*licen\|licen.*cecil" --include=*.md --include=*.toml --include=*.rs --include=*.py . 2>/dev/null | cut -c1-200 | head -8
ls ~/gk/ports/infinitevania/infinitevania/licenses 2>/dev/null | head -30
