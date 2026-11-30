# Skelethrone: The Chronicles of Ericona

| | |
|---|---|
| Estado | **não testado** (port montado) |
| Aparelhos | — (alvo: 2 GB) |
| Como funciona | gmloader-next (GameMaker VM, GOG 1.5.5.0) |
| O jogador fornece | jogo GOG (Windows) |
| Terceiros (não inclusos) | gmloader-next e suas bibliotecas, `base.port` |
| Port | doster00 |
| Licença do que está aqui | nossos scripts |

`mkport.py` monta o port, `repack.py` reempacota, `tools/` tem os patches e medições (`skelpatch.py`,
`halfport.py`, `yytexhalf.c`, `fpscount.c`...). As texturas externas (1,5 GB em `.yytex`) são o desafio de
memória. Análise completa: `ESTADO.md`.

Nenhum arquivo do jogo está nesta pasta.
