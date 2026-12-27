#!/bin/bash
cd ~/fzerogx/src
make -k test -j8 > /tmp/fz-test.log 2>&1; echo "exit=$?"
grep -cE "PASS|ok" /tmp/fz-test.log; grep -E "error|FAIL|No rule" /tmp/fz-test.log | head -15
sed -n '340,440p' Makefile
