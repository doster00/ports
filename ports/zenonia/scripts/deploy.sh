#!/bin/bash
# Envia o Zenonia T2 ao R36S em /roms/ports/zenonia (testes por SSH; launcher do menu vem depois).
# Uso: deploy.sh [bin|all]   (all = também segmentos + romfs.section, conferido por SHA-256). Dados do jogo: só no console do usuário.
set -euo pipefail
IP=${IP:-IP-DO-CONSOLE}; G=/roms/ports/zenonia; E=/d/Projetos/ports/zenonia
GU=$E/build
ssh -n ark@$IP "mkdir -p $G/bin $G/data $G/saves $G/reports"
scp -q $E/build/bin/zn-nx ark@$IP:$G/bin/zn-nx.new && ssh -n ark@$IP "chmod +x $G/bin/zn-nx.new; mv -f $G/bin/zn-nx.new $G/bin/zn-nx; sha256sum $G/bin/zn-nx | cut -c1-16"
scp -q $E/console/run-test.sh $E/console/inject.py $E/console/port.env $E/console/exitwatch.py $E/console/NEXTOSSETTINGS.txt $E/console/poolmem.py $E/console/memcat.py $E/console/pmp.sh ark@$IP:$G/
ssh -n ark@$IP "[ -f $G/data/shared-font.ttf ] || cp /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf $G/data/shared-font.ttf 2>/dev/null || true"
if [ "${1:-bin}" = all ]; then
  for f in $GU/guest/*.seg; do scp -q "$f" ark@$IP:$G/data/; done
  sz=$(stat -c%s $GU/guest/romfs.section)
  ssh -n ark@$IP "cd $G/data; [ \"\$(stat -c%s romfs.section 2>/dev/null)\" = $sz ]" || scp -q $GU/guest/romfs.section ark@$IP:$G/data/romfs.section
  echo "local:   $(sha256sum $GU/guest/romfs.section | cut -c1-16)"
  ssh -n ark@$IP "cd $G/data; echo \"console: \$(sha256sum romfs.section | cut -c1-16)\"; ls | wc -l; df -h /roms | tail -1"
fi
