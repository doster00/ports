#!/bin/bash
grep -E 'rate:|scene ->|fps |copyrun:|signal|Runtime error|fatal' /tmp/vgxrun.log | tail -30
ps -eo pid,etimes,pcpu,comm | grep -E 'WiiCompiled|timeout|perf|vgxrun|emulation'
ls -lh /roms/ports/nsmbw/diag16/baseline-*/perf*
