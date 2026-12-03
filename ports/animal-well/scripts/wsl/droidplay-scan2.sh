#!/bin/bash
cd ~/sw/droidplay-core
echo "== LSE/v8.1+ no asm do host e no reescritor"
grep -n -i -E '\b(cas|casa|casal|casl|ldadd[a-z]*|swp[a-z]*|ldset[a-z]*|ldclr[a-z]*)\b' dm/host/*.S dm/gfx/nvn/*.S 2>/dev/null | head
ls dm/tools 2>/dev/null | head; git ls-tree -r --name-only HEAD dm/tools | grep -E 'nso_asm|patch_nso|rewrite' | head
echo "== x18 nos gates (entry.S)"
grep -n -i 'x18' dm/host/entry.S | head -40
echo "== dm_slots_x18_restore / plat_android"
grep -n -E '^[a-z].*\(' dm/android/plat_android.c | head -60
echo "== Android-only em dm/host e dm/android compat"
ls dm/android/compat | head -40
grep -l -E 'AHardwareBuffer|ANativeWindow|__android_log|AAudio|AMedia|ALooper' dm/host/*.c dm/android/*.c dm/android/*.inc 2>/dev/null
echo "== front_cli"
sed -n 1,80p dm/android/front_cli.c
