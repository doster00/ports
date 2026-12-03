#!/bin/bash
set -e
cd ~/sw/droidplay-core
git sparse-checkout add /dm/gfx/ /dm/third_party/vulkan-headers/ /dm/third_party/stb_vorbis/ /dm/third_party/bcdec/ /dm/third_party/libvpx/ /dm/third_party/README.md /dm/tools/ /dm/games/game.py
du -sh dm/gfx dm/third_party dm/tools
ls dm/gfx | head -30
grep -n '#include' dm/android/compat/dm_android.h | head -30
