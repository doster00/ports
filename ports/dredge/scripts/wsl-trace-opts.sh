#!/bin/bash
cd ~/gk/pmu-main/docs
grep -n -o -E "\`UA_[A-Z_]*(TRACE|HOOK|CALL|STACK|WATCH|DUMP|BT|PROBE)[A-Z_]*[^\`]*\`" runtime.md il2cpp.md profiling.md 2>/dev/null | sort -u | head -30
grep -n -i -E "addressables|AsyncOperation|scene load.*stuck|loading screen" il2cpp.md runtime.md porting.md 2>/dev/null | head -15
