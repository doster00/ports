#!/bin/bash
tail -8 /tmp/gow-g52-test/log.txt
grep -E 'GXM_FATAL|APPLICATION_START|GAME|executable=|PRESENT-RECT' /tmp/gow-g52-test/log.txt | tail -12
find /tmp/gow-g52-test -maxdepth 1 -type f -name '*.ppm' -printf '%f\n' | tail -8
