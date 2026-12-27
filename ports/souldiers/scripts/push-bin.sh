#!/bin/bash
# PC: envia ua_host, port.env e launcher do pacote para o R36S (o jogo nao pode estar rodando); guarda .orig na 1a vez
export MSYS_NO_PATHCONV=1; B=D:/Projetos/ports/souldiers/build/pkg; G=/roms/ports/souldiers; cd /d/Projetos/ports/minishoot/scripts
python r36s.py run "pgrep -x ua_host && exit 1; cd $G && for f in ua_host port.env; do [ -f \$f.orig ] || cp \$f \$f.orig; done; [ -f ../Souldiers.sh.orig-so ] || cp ../Souldiers.sh ../Souldiers.sh.orig-so" || exit 1
python r36s.py put $B/souldiers/ua_host $G/ua_host.new; python r36s.py put $B/souldiers/port.env $G/port.env.new; python r36s.py put $B/Souldiers.sh /roms/ports/Souldiers.sh.new
python r36s.py run "cd $G && mv ua_host.new ua_host && mv port.env.new port.env && mv ../Souldiers.sh.new ../Souldiers.sh && sha256sum ua_host && sync"
