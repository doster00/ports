#!/bin/bash
L=~/mgv/runs/$1/log.txt
grep -a "AUDOUT_HOST_PROFILE" $L | tail -2; grep -a "BC_PRESENT_DRAWS" $L | tail -2; grep -a "frame probe" $L | sort | uniq -c | tail -3
grep -a -E "^(BC_FIRST_DRAW|NVN_LC2_PROGRAM_REAL|EW_UBO_PROGRAM|NG_UNBOUND|EW_NULL|MOMO_CLEAR_COLOR|BC_SAMPLER_SLOTS|HID|BC_HID)" $L | sort | uniq -c | head -30 | cut -c1-220
