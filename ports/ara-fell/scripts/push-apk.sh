#!/bin/bash
# PC (Git Bash): troca a APK (e o json) do port no R36S pela instalação do PC; confere hash; o OBB só vai se mudou
H=ark@${R36S_HOST:-$CONSOLE_IP}; G=/roms/ports/arafell; W=//wsl.localhost/Ubuntu-26.04/home/usuario/gk/af-inst/arafell
ssh $H 'pgrep -x ua_host' && { echo "jogo aberto"; exit 1; }
for f in AraFell.apk main.1.com.pmunity.arafell.obb android_package.json plugins.map ua_host port.env; do
  s=$(sha256sum < $W/$f | cut -d' ' -f1); r=$(ssh $H "sha256sum < $G/$f" | cut -d' ' -f1); [ $s = $r ] && { echo "igual $f"; continue; }
  ssh $H "cat > $G/$f.new" < $W/$f && ssh $H "[ \$(sha256sum < $G/$f.new | cut -d' ' -f1) = $s ] && mv $G/$f.new $G/$f && sync && echo trocado $f"
done
ssh $H "cat > '/roms/ports/Ara Fell.sh.new' && mv '/roms/ports/Ara Fell.sh.new' '/roms/ports/Ara Fell.sh'" < "$W/../Ara Fell.sh"
