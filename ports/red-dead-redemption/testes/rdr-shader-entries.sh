#!/bin/bash
for f in /home/ark/rdr-shaders/*.spv.txt; do
  printf '%s ' "$f"
  grep 'OpEntryPoint' "$f"
done
