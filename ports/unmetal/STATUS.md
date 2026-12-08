# UnMetal (Switch 1.2.0) no R36S — estado

Atualizado em 07/12/2026. Alvo: R36S (dArkOS, Mali-G31, ~895 MB). Registro: `experiments/2026-12-07-triagem-e-build.md`.

## Resumo
| Item | Estado | Evidência |
|---|---|---|
| Origem | NSP base v0 + atualização v262144 (1.2.0) do usuário, em `<Downloads>/Unmetal [NSP]` | `scripts/wsl/preparar-switch.sh` |
| Triagem | engine própria Unepic (`main` = `bwin.nss`, 0,76 MB de código, `.bss` 164,5 MB) + `subsdk0` = `opengl` (EGL/GL NVIDIA, **não NVN**); sem `subsdk1` | `swpkg.py nso`, `experiments/main-nso.json` |
| Rota | Switch NSO nativo sobre o runtime do Gunbrella/Crypt Custodian (NextOS GPL3 + substituições em `src/tools/build.py`) | ROUTES.md, linha Switch |
| Preparação | 12 segmentos, 26 ganchos (EGL + nv::), 0 traps no opengl, RomFS 512 MB (12.260 arquivos) | `build/guest/prepare-report.json` |
| Compilação | **ok**: `build/bin/unmetal-nx` sha256 `ec61b97f…810f` | `scripts/wsl/build.sh` |
| Aparelho | **roda no R36S (<IP do console>)** 45–50 s sem STOP, 60 fps medidos (XX_FPS), RSS ~295 MB, 62–70 °C | `build/bin/unmetal-nx` sha256 `211c2a97…66cc` |
| Imagem | **menu de título completo na captura GL, 60 fps** (emulação de função fixa `src/cc/um_ff.h`: shader único, arrays do cliente→VBO, GL_QUADS→EBO; viewport 1280x720 só reduzido no FBO 0). Falta usuário ver na tela; conferir proporção (captura sai 640x480 cheia) | `build/bin/unmetal-nx` `98a7813a…96c8`, `experiments/2026-12-07-funcao-fixa.md`, `captures/2026-12-07-ff3/` |
| Fase | **1.ª fase jogável por captura, 56–60 fps** (queda de ~5 s no carregamento), RSS 340 MB, 77 °C | `experiments/2026-12-07-controle-som.md`, `captures/2026-12-07-input1/` |
| Som / controle / saves | audren gera áudio (nonzero-samples, até 33 vozes); silêncio era volume 0% do run-test (agora `AGG_VOL`). A/B/direcional ok; START físico não chegava no teste (R36S: START = BTN_TRIGGER_HAPPY2, faltava `get_controls` no run-test); START injetado agora chega (0x400). Saves em `saves/` | `experiments/2026-12-07-controle-som.md` |

## Diferenças em relação ao Gunbrella
- `prepare.py`: `ORDER` sem `subsdk1` (UnMetal não tem módulo de multimídia); `AGG_MULTIMEDIA_*` removido (não usado).
- `build.py`: só nome do binário/processo. Os ajustes de GameMaker (`CC_TEX_HALF`, `GB_*`, applet v8, audout) ficam
  presentes mas inofensivos; `nn::audio` do main indica **audren** (caminho do Aggelos com REV5/PCM16 já corrigido).

## Correções de 07/12 no aparelho (em `src/tools/build.py`)
1. STOP `AUDREN_REVISION_UNSUPPORTED` 0x3b564552: audren **REV11** tratada como REV12 (mesmos layouts; REV12 só acrescenta compressor/splitter, aqui 0/0).
2. STOP `UNIMPLEMENTED_IPC_COMMAND` 0x43 no EP_APP_FUNCTIONS: `SetGamePlayRecordingState` (67) aceito sem efeito.
4. RTs RGB8 (`format=GL_RGB`) não viravam mais RGBA8 inválido: textura 316 passou de 0x0 a 1280x720 (binário `4faf62a8…9abb`).
3. Captura GL (`CC_GLSHOT=1` + `AGG_ENV=XX_CAPTURE=1`) não gravava: erro GL antigo na fila descartava o quadro; fila esvaziada antes do `glReadPixels`.

## Próximo (em ordem)
0. Pelo launcher do ES (`UnMetal.sh`, que chama `get_controls`): usuário testa START físico, som e proporção. Se START falhar, logar `SDL_GAMECONTROLLERCONFIG` no launcher.
0a. ~~Tela preta~~ resolvida (07/12). Próximo: usuário olhar a tela (proporção 16:9 vs esticado), depois injeção de START/A para entrar no jogo e medir fps em fase.

1. Ligar o R36S no Wi-Fi; `AGG_HOST=ark@<ip> bash scripts/install-r36s.sh` (copia binário, launcher e ~560 MB de dados).
2. `NOBUILD=1 AGG_HOST=ark@<ip> AGG_SHOTS="10 20 30 45" bash scripts/deploy-test.sh 50` → ler `STOP`/erros do run.log e as capturas.
3. Esperado no 1.º boot: serviço/IPC não coberto (47 serviços no NPDM: `irs`, `hwopus`, `ldn`, `nfp`…), revisão do audren,
   memória (bss 164 MB é zero preguiçoso). Uma correção por vez em `build.py`/`src/cc`.
4. Depois do título: controle (injeção), som, saves, fps; perfil do R36S no `dist/UnMetal.sh`; usuário confirma na tela.

## Antes do RG52 Mini (revisão de 07/12/2026, só leitura, sem aparelho)
- Rotação: janela SDL2 **do sistema** (`libSDL2-2.0.so.0` dinâmica, FULLSCREEN_DESKTOP) e apresentação pelo drawable
  (`xx_gles.h` panel_w/h + `cc_present.h` content rect, `XX_ASPECT=preserve`) → o SDL2 do dArkOS RG52 já gira; rg52rot
  (feito p/ SDL3 estático) não se aplica. 1280x720 = exatamente o modo portátil do jogo, sem faixas. Não testado.
- 2 GB: o launcher não liga CC_TEX_HALF/GB_* nem port_clocks.py (R36S-only, limite <1,5 GB) — correto.
- Saída: combo interno MOMO_EXIT_CHORD (SELECT+START via SDL GameController BACK+START). Mapa do RG52 tem `guide:b8`+`back:b8`;
  no SDL2 o b8 deve gerar BACK também, mas conferir; plano B = exitwatch.py (entries/select-start-saida.md).
- glibc máx. 2.27, pilha RW: ok no dArkOS 2.41.
- Falta: script de instalação genérico (`install-r36s.sh` tem IP do R36S e copia ferramentas de teste), pacote
  (zip/README/port.json) e as pendências do próprio R36S (START físico, som, proporção pelo ES).

## Dados do jogo
`gamedata/switch/{ExeFS,romfs,romfs.section}` e `build/guest/*.seg` são dados do jogo: nunca no zip.
