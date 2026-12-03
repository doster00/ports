#!/bin/bash
cd ~/sw/droidplay-core
sed -n 1,200p dm/android/README.md
echo "=================== CMAKE"
cat dm/android/CMakeLists.txt | head -150
