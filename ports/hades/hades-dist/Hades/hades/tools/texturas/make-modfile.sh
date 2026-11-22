#!/bin/bash
# Gera Mods/TexturasLeves/modfile.txt a partir dos .pkg convertidos em Mods/TexturasLeves/720p/.
# uso: make-modfile.sh <pasta do mod>
M="${1:?pasta do mod}"
{
if [ "${2:-}" = --6x6 ]; then
  echo ":: Texturas medias para consoles RK3562 com 1 GB (RG43V/RG43H): as texturas ASTC 5x5 do jogo foram"
  echo ":: recomprimidas em ASTC 6x6 (formato que o motor ja usa); as 6x6 e 8x8 ficam como estao. Mesma largura"
  echo ":: e altura. Os .pkg sao gerados no aparelho a partir do APK do jogador (convert.sh --6x6)."
elif [ "${2:-}" = --metade ]; then
  echo ":: Texturas pela metade para consoles de 1 GB com tela pequena (R36S)"
  echo ":: Cada textura ASTC do jogo foi reduzida a metade da largura e da altura (1/4 da memoria de video)."
  echo ":: O cabecalho de cada uma continua com o tamanho original; o hdloader com texhalf=1 cria as imagens"
  echo ":: na metade. Os .pkg sao gerados no aparelho a partir do APK do jogador (convert.sh --metade)."
else
  echo ":: Texturas leves para consoles com 1 GB (RG43H, RG43V)"
  echo ":: As texturas ASTC 5x5 e 6x6 do jogo foram recomprimidas em ASTC 8x8 (formato que o proprio motor"
  echo ":: ja usa), com a mesma largura e altura: ~metade da memoria de video, coordenadas dos atlas intactas."
  echo ":: Os .pkg sao gerados no aparelho a partir do APK do jogador (convert.sh); nada do jogo vem no pacote."
fi
  echo
  echo "Load Priority 50"
  for f in "$M"/720p/*.pkg; do
    [ -f "$f" ] || continue
    b=$(basename "$f")
    echo
    echo "To \"iOS/Packages/720p/$b\""
    echo "Replace \"720p/$b\""
  done
} > "$M/modfile.txt"
grep -c '^Replace' "$M/modfile.txt"
