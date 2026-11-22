# Children of Morta

| | |
|---|---|
| Estado | **parado** |
| Aparelhos | RG52 Mini |
| Como funciona | Unity (loader smq + `smq-adapter`) |
| O jogador fornece | APK Android do jogo |
| Terceiros (não inclusos) | loader smq (NextOS) |
| Licença do que está aqui | adaptador GPL-3.0-or-later; scripts GPL-3.0-only |

Roda a 30 fps e mostra o loading, mas fica no estado "init" (`GameManager_InitState.Update`) sem chegar à tela de título. Próximo passo anotado: desmontar `GameManager_InitState::Update`.

Nenhum arquivo do jogo está nesta pasta.
