# 16/12/2026 — Fases B/C: do primeiro boot à tela de título (RG43H, <ip-do-console>)

Rodadas com `scripts/cycle.sh <tag> <collect> <s>` (compila no WSL → envia → `run.sh` → importa shaders → PNG).
Diagnóstico por força: `scripts/force.sh <tag> <modo> <hash>`. Saídas em `runs/<tag>/` (fora do Git).
Console: RG43H Pro, dArkOS, ES parado/religado pelo `run-test.sh`, volume 0.

| Rodada | Mudança (uma por vez) | Resultado |
|---|---|---|
| c1 | binário inicial (`054d1211…`), coleta | NVN sobe (Mali-G52, ES 3.2), 22 dumps; para em `AUDREN_DEVICE_PARAMETER` |
| c2 | `audren.h`: registra revisão | revisão = **REV15** (0x3f564552); host aceitava até REV12 |
| c3 | REV13–15 tratadas com o layout do REV12 (`audren*.h.before-rev13`) | passa; para em `UNIMPLEMENTED_SERVICE hwopus` |
| c4 | negar `hwopus` no sm: | SDK aborta (`GUEST_SVC_BREAK 0x1015`) → serviço é obrigatório |
| c5 | **`hwopus.h` novo** (libopus.so.0 por dlopen; manager 0–9, decoder 0–7) | Wwise só pede tamanho do buffer (cmd 8); para em textura `target=5` (MSAA 2×, 1280x720) |
| c6 | MSAA → 2D de 1 amostra (`nvn_textures.h.before-msaa`) | **primeiro draw**; para em `NVN_LC2_TEXTURE_BINDING_UNDEFINED` (slot 1 nunca ligado) |
| c7 | slot sem textura → textura 1x1 do host (`nvn_render.h.before-unbound`; `NG_UNBOUND_STOP=1` volta a parar) | quadro branco; `CPU_FAULT pc=0` (proc NVN devolvido NULL) |
| c8 | procs NVN desconhecidos viram stub numerado que diz o nome (`nvn_bridge.h.before-unkstub`) | chamada = `nvnCommandBufferDownsample` |
| c9 | **Downsample** = comando 401, `glBlitFramebuffer` de cor (`nvn_entries.inc/nvn_commands.h.before-downsample`) | 300 s sem parar, ~19 q/s; tela **azul** sólida |
| f1–f7, u1–u5, p1–p2, a1, b1, g1 | bisseção do azul (força tex/ucol/textint/texw, dumps de uniforms, censo de passes, blend off, log de BindProgram) | ver abaixo |
| c11 | classificação de shader por SPH (`-DT2_SHADERS=1` + sem SPH = compute; `nvn_shaders.h.before-ngclass`) | azul some; 7 draws/quadro em placeholder (shaders novos) |
| c12 | tradutor: FSET imediato + SHF.L/SHF.R reg (`translator.py.before-ngfset`); catálogo 26/26 | **logo Dotemu e tela de título corretos** (`captures/marcos/2026-12-16-c12-*.png`) |

## Causa do azul (lição geral)
O host classificava programa como compute quando `control+0x70c == 0xc`. No NVN 19.x esse campo vale 0xc também em
shaders gráficos (o comentário do Terminator 2D já avisava). O programa gráfico 18/x ligado com máscara 0x3 era
ignorado como "compute" e o draw seguinte usava o programa anterior (`textura × fcb3_0`) com o buffer de uniforms do
programa certo (`_TexelSize` = 1/960, 1/540, 960, 540) → `rgb × (0,001; 0,0018; 960)` = azul puro.
Como foi achado: `force tex` (branco) × `textint` (azul) isolou o 4.º componente/uniform; `MOMO_UNIFORM_PAIR` mostrou
o buffer de 32 B no draw errado; `NG_BIND_FRAME` mostrou o objeto ligado que não estava entre os programas gráficos.

## Estado no fim de c12
- Binário `a2be0418…` (catálogo 26 shaders: 10 vertex + 16 fragment). RSS pico 1,81 GB; MemAvailable mín. ~65–85 MB
  (apertado; zram ativa). Título estático do quadro 1200 ao 5400 (esperando botão).
- Pendente: shader vertex `221472e5` usa SSBO (LDG via `c0[0x110]`) + instância — hoje LDG = 0 e `c0` = 0 (provisório
  no `gen_catalog.py`). `BindStorageBuffer*`, `Draw*Instanced` continuam sem implementação (stubs que param com nome).
- Som: hwopus responde só tamanho; Wwise ainda não abriu decodificador nesta parte.
