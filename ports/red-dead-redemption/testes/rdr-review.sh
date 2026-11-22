#!/bin/bash
set -u
stat /roms/ports/rdr/log.txt
grep -E 'preset|scale|swapchain|surface|extent|VK:|AAudio|fps|error|failed|Netflix' /roms/ports/rdr/log.txt | head -100
cat /home/ark/rd-make.log
grep -A45 'static ABI_ATTR void preset_hook' /home/ark/rd-build/src/rd_main.cpp
ls -l /tmp/*rd* /tmp/*shot* /home/ark/*rd* 2>/dev/null | head -60
command -v ffmpeg
command -v g++
git -C /home/ark/rd-build status --short 2>/dev/null || true
