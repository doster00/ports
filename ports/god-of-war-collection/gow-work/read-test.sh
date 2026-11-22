#!/bin/bash
grep -E 'PROFILE-SELECT|DEPTH|HALF-ATTR|GXM_FATAL|ERROR|FATAL|PRESENT-RECT' /tmp/gow-g52-test/log.txt | head -25
find /tmp/gow-g52-test -maxdepth 2 -type f -printf '%f %s\n' | head -30
ps -eo comm= | grep -E 'gow|emulationstatio'
