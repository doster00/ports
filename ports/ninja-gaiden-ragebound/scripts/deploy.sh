#!/bin/bash
# Envia o NG T2 ao RG43H em /roms/ports/ninjagaiden (só testes por SSH; o launcher do menu vem depois).
# Uso: deploy.sh [bin|all]   (all = também segmentos + romfs.section, conferidos por SHA-256)
set -euo pipefail
IP=${IP:-IP-DO-CONSOLE}; G=/roms/ports/ninjagaiden; E=/d/Projetos/ports/ninjagaiden
GU=/d/Projetos/ports/ninjagaiden/build
ssh -n ark@$IP "mkdir -p $G/bin $G/data $G/saves $G/reports"
scp -q $E/build/bin/ng-nx ark@$IP:$G/bin/ng-nx.new && ssh -n ark@$IP "chmod +x $G/bin/ng-nx.new; mv -f $G/bin/ng-nx.new $G/bin/ng-nx; sha256sum $G/bin/ng-nx | cut -c1-16"
scp -q $E/console/run-test.sh $E/console/inject.py $E/console/port.env ark@$IP:$G/
scp -q $E/console/exitwatch.py $E/console/NEXTOSSETTINGS.txt $E/console/menu-test.sh ark@$IP:$G/
scp -q "$E/console/Ninja Gaiden Ragebound.sh" ark@$IP:/roms/ports/ng-launcher.tmp && ssh -n ark@$IP "cd /roms/ports; chmod +x ng-launcher.tmp; mv -f ng-launcher.tmp 'Ninja Gaiden Ragebound.sh'"
ssh -n ark@$IP "[ -f $G/data/shared-font.ttf ] || cp /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf $G/data/shared-font.ttf"
if [ "${1:-bin}" = all ]; then
  for f in $GU/guest/*.seg; do scp -q "$f" ark@$IP:$G/data/; done
  ssh -n ark@$IP "cd $G/data; [ \"\$(stat -c%s romfs.section 2>/dev/null)\" = 1058286156 ]" || scp -q $GU/guest/romfs.section ark@$IP:$G/data/romfs.section
  ssh -n ark@$IP "cd $G/data; sha256sum romfs.section | cut -c1-16; ls | wc -l; df -h /roms | tail -1"
fi
