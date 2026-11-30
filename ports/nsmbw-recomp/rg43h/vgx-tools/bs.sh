#!/bin/bash
# bs.sh true|false pasta : roda com battery_saver=$1 e baixa a sequência
O="-o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR"
ssh $O ark@$CONSOLE_IP 'C=$HOME/.local/share/WiiCompiled/Config.toml; cp $C /tmp/Config.toml.bak; sed -i "s/^battery_saver = .*/battery_saver = '$1'/" $C; find /tmp -maxdepth 1 -name "vgxseq_*.ppm" -delete; /tmp/vgxrun.sh 75 GXV_SHOTSEQ=100,40,1500 GXV_COPYLOG=0-4000 '"$3"'; cp /tmp/Config.toml.bak $C; grep battery $C'
cd /mnt/d/Projetos/ports/nsmbw-recomp/rg43h/vgx-tools/out/$2 && scp $O "ark@$CONSOLE_IP:/tmp/vgxseq_*" .
