#!/bin/bash
cd ~/gk/pmu-main
grep -rn -E "UA_PAD[A-Z_]*|UA_GAMEPAD[A-Z_]*|UA_JOY[A-Z_]*" --include=*.c --include=*.h --include=*.md -o runtime docs 2>/dev/null | sed 's/.*://' | sort | uniq -c | head -30
grep -rn "getName\b\|\"getName\"" runtime/jni/up_input*.c runtime/jni/*.c 2>/dev/null | grep -i -E "device|input" | head -10
ls ~/gk/dredge/port/dredge; cat ~/gk/dredge/port/dredge/port.env 2>/dev/null | head -40
