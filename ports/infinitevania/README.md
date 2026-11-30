# Infinitevania

| | |
|---|---|
| Estado | **jogável** (30 fps cadenciados na fase) |
| Aparelhos | RG43H (2 GB) |
| Como funciona | pmunity (Unity 2022.3.62f3 Mono, build Windows D3D11) + patch Cecil `ivpatch` + `vsyncpace.so` |
| O jogador fornece | jogo Steam (Windows) + FMOD Engine 2.02.04 Android (fmod.com) + doador Unity (`donors/receita/LEIA.md`) |
| Terceiros (não inclusos) | portmaster-unity, player Android da Unity (doador), FMOD |
| Port | doster00 |
| Licença do que está aqui | nossos scripts e código |

- `patch/ivpatch`: patch do `Assembly-CSharp.dll` que o setup roda no aparelho, sobre a cópia do jogador
  (tela "Pressione Qualquer Botão" com pad genérico, câmera duplicada desligada, varreduras periódicas espaçadas,
  botões de resolução sem efeito, névoa obedecendo à opção do menu). Binário linux-arm64 autocontido.
- `patch/vsyncpace`: LD_PRELOAD de `SDL_GL_SwapWindow` só no `ua_host`: cada quadro fica 2 refreshes na tela
  (30 fps exatos; o SDL KMSDRM ignora swap interval 2).
- `scripts/package.sh`: gera o port com `pmu port new` e empacota (zip sem dados do jogo).
- Imagem: 768x576 esticado para 1024x768; luzes, névoa e partículas do jogo começam desligadas (religáveis no menu).

Estado detalhado e medições: `STATUS.md`. Pendente: setup completo a partir do zip, saves.

Nenhum arquivo do jogo está nesta pasta.
