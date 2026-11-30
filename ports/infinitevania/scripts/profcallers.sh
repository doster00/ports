#!/bin/bash
# profcallers.sh PROF.txt T1 T2 ... : quem chama cada função no UnityMain
P=$1; shift
for t in "$@"; do
  ~/gk/target-pmu-host/release/pmu-dev profsum "$P" --thread UnityMain --callers "$t" --top 10 2>&1 | sed -n '/callers of/,/blocked/p' | head -12
done
