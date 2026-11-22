#!/bin/bash
for f in /home/ark/rdr-shaders/*.spv.txt; do
  echo "$f"
  grep -E 'OpCapability|OpTypeRuntimeArray|NonUniform|OpTypeImage' "$f"
done
/home/ark/rdr-spirv/root/usr/bin/spirv-opt --help | grep -A 5 -E 'trim-capabilities|remove-unused'
systemctl is-active emulationstation
