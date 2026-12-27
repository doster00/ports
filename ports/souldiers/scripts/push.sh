#!/bin/bash
# PC: push.sh <arquivo local> <nome em ports/souldiers>: envia, confere o sha256 e troca com mv (jogo fechado)
H=ark@${R36S_HOST:-IP-DO-CONSOLE}; G=/roms/ports/souldiers; s=$(sha256sum "$1" | cut -d' ' -f1)
ssh $H "! pgrep -x ua_host && cat > $G/$2.new" < "$1" && ssh $H "[ \$(sha256sum $G/$2.new | cut -d' ' -f1) = $s ] && mv $G/$2.new $G/$2 && chmod +x $G/$2 && sync && echo ok $2 ${s:0:12}"
