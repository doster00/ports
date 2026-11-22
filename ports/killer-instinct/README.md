# Killer Instinct (correção para o ki-recomp)

| | |
|---|---|
| Estado | **funciona** |
| Aparelhos | RG52 Mini |
| Como funciona | LD_PRELOAD `kifix.so` |
| O jogador fornece | o port ki-recomp e a ROM do jogador |
| Terceiros (não inclusos) | ki-recomp (dehalbuq) e o launcher dele |
| Licença do que está aqui | nosso código |

Centraliza a imagem 4:3 (o jogo apagava a centralização do SDL a cada quadro). No launcher original foi acrescentado `LD_PRELOAD= $GPTOKEYB "$(basename "$BIN")" &` para SELECT+START sair.

Nenhum arquivo do jogo está nesta pasta.
