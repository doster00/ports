# Pokémon Anil (correção de rotação no RG52 Mini)

| | |
|---|---|
| Estado | **não confirmado** no RG52 (no RG43H abre normalmente) |
| Aparelhos | RG52 Mini (painel retrato 720x1280) |
| Como funciona | launcher do port mkxp-z com `rg52rot.so` (LD_PRELOAD que gira a imagem), giro padrão 270° |
| O jogador fornece | o port Pokémon Anil v4.14 (pacote R36SPORTSBR) |
| Terceiros (não inclusos) | o port original e o mkxp-z |
| Port | doster00 |
| Licença do que está aqui | nosso launcher |

`pacote/anil/launch.sh` substitui o launcher do port; o `rg52rot.so` sai de `rg52rot.c`
(em [wario-land-rg52rot](../wario-land-rg52rot/)). Instruções: `pacote/anil/LEIA-ME-rotacao-RG52.txt`.
`RG52ROT_DIR=90` inverte o sentido; `RG52ROT=0` desliga.

Nenhum arquivo do jogo está nesta pasta.
