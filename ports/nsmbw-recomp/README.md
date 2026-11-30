# New Super Mario Bros. Wii (recompilação + VGX)

| | |
|---|---|
| Estado | **funciona no RG43H** (30/30); R36S ~20 imagens/s; **pausado** |
| Aparelhos | RG43H, R36S |
| Como funciona | recompilação estática WiiCompiled + renderizador VGX (GLES) |
| O jogador fornece | o disco do jogo (extraído) |
| Terceiros (não inclusos) | WiiCompiled (runtime, aurora), o binário recompilado |
| Port | doster00 |
| Licença do que está aqui | nossos scripts e o patch |

- `rg43h/vgx-tools/base-vgx-rg43h-vgx.patch`: nossas mudanças no runtime do WiiCompiled (VGX, HLE de GX, áudio).
  Não contém código gerado a partir do jogo.
- `rg43h/vgx-tools/`: scripts de build, PGO, medição e comparação (`CONSOLE_IP` aponta o console; SSH por chave).
- `rg43h/port/`: launcher e ferramentas do port (`exitwatch.py`, `rg52rot.c`).
- Estado e histórico: `STATUS.md`, `rg43h/ESTADO-VGX.md`, `rg43h/VGX-PLANO.md`.

O binário recompilado e o disco nunca entram aqui.
