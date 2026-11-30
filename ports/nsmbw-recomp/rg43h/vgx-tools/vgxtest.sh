#!/bin/bash
O="-o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR -o ConnectTimeout=8"
S=/mnt/d/Projetos/ports/nsmbw-recomp/rg43h/vgx-tools/out
cd ~/nsmbw/build-a64-vgx
scp $O WiiCompiled ark@$CONSOLE_IP:/roms/ports/nsmbw/WiiCompiled.vgx
ssh $O ark@$CONSOLE_IP "rm -f /tmp/vgx_*.ppm; /tmp/vgxrun.sh ${1:-70} ${2:-GXV_TEXLOG=300 GXV_SHOT=300}"
scp $O ark@$CONSOLE_IP:/tmp/vgxrun.log $S/run.log
scp $O ark@$CONSOLE_IP:/tmp/vgx_win.ppm $S/win.ppm 2>/dev/null
cd $S && python3 /mnt/d/Projetos/ports/nsmbw-recomp/rg43h/vgx-tools/ppm2png.py win.ppm win.png 2>&1 | tail -2
