#!/bin/bash
cd ~/gk/portmaster-unity/runtime/host
sed -n 1,80p framerate.c | grep -E "^\s*(/\*|\*|//)" | cut -c1-200 | head -70
grep -n -E "getenv\(\"UA_[A-Z_]+\"" framerate.c | cut -c1-160
