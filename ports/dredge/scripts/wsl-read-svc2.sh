#!/bin/bash
cd ~/gk/pmu-main/runtime/jni
sed -n 100,170p up_services.c
echo ======
sed -n 640,700p up_services.c
echo ======
grep -n "fj_new_by_name\|fj_set_field\|fj_call(" up_internal.h fakejni.h 2>/dev/null | head
grep -rn "h_false\b\|H(h_false)" up_*.c | head -3
git -C ~/gk/pmu-main status --short | head
