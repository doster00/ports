#!/bin/bash
set -eu
D=$1
sudo -n perf report -f -i "$D/perf.data" --stdio --no-children --sort pid,dso,symbol -g none > "$D/perf-report.txt" 2> "$D/perf-report-errors.txt"
sudo -n perf script -f -G -i "$D/perf.data" -F tid,period,ip,sym,dso > "$D/perf-samples.txt" 2> "$D/perf-script-errors.txt"
head -30 "$D/perf-report.txt"
head -8 "$D/perf-samples.txt"
