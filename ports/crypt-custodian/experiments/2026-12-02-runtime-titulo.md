# 02/12/2026 — Runtime NextOS (a partir do Aggelos) até a tela de título no RG43H

Objetivo: montar o runtime para os 5 NSO do Switch 1.0.3 e chegar ao primeiro quadro no RG43H ($CONSOLE_IP, dArkOS 1.13).

## O que foi montado
- `src/nextos/`: cópia sem edição do runtime do Aggelos (20XX/PortCompat, GPL3, ver `PROCEDENCIA.md`).
- `src/tools/prepare.py`: do Aggelos, sem a parte GLEW; 26 ganchos = 18 EGL do `opengl` + 6 `nv::` do 20XX +
  `nv::GetGraphicsMemoryInfo` e `nv::DumpGraphicsMemoryInfo` (sdk). O `opengl` não exporta `gl*` (lista "faltando" é esperada).
- `src/tools/build.py`: remendos de texto conferidos (lista abaixo); saída `build/bin/cryptcustodian-nx`.
- `src/cc/cc_shims.h` (GPA → shim do 20XX, ausente = NULL; ganchos nv; SIGABRT com backtrace), `src/cc/cc_ipc.h` (IPC do Aggelos + `set` 9, `irs`, `hid` sem saída).
- `scripts/wsl/preparar.sh` (RomFS cru 519 MB + prepare), `scripts/wsl/build.sh`, `scripts/deploy-test.sh`, `dist/test/run-test.sh`.
- No console: `/roms/ports/cryptcustodian/{bin,data,saves,reports}` (data = dados do doster00, só teste).

## Paradas, na ordem, e correção
| # | Parada | Causa | Correção |
|---|---|---|---|
| 1 | `UNSUPPORTED_LAUNCH_PARAMETER_KIND detail=1` | `PopLaunchParameter(1)` | 0x480 (0x680 → SDK aborta, testado) |
| 2 | `set` 9 | `GetKeyCodeMap2` | buffer zerado |
| 3 | `malloc(): invalid size (unsorted)` | normalizador de shaders do 20XX não conta `#extension` no malloc (achado por backtrace + addr2line) | malloc `ver_len + 2*pos + …` |
| 4 | `INVALID_ROMFS_READ_RANGE 0x13284160` | `audiogroup1.dat` numa leitura | limite 1 GiB |
| 5 | `AUDOUT_PCM_RANGE` | `next`/`data_offset` com lixo | zerados |
| 6 | `hid` 128 | `SetNpadHandheldActivationMode` | sucesso (todo `hid` sem saída) |
| 7 | `UNIMPLEMENTED_SERVICE irs` | câmera IR | endpoint `EP_CC_IRS` |
| 8 | `CPU_FAULT sdk+0x402768` | `nv::Dump/GetGraphicsMemoryInfo` no driver NVIDIA | ganchos |
| 9 | `INVALID_SESSION_HANDLE` | `irs` 304 sem handle | memória compartilhada 0x8000 |

## Resultado (binário sha256 `74a53f5ce4400b8e…`)
- **Rodou no aparelho e chegou à tela de título** (captura kmsgrab `captures/title/shot-140.png`: logo, START/OPTIONS/CREDITS,
  "Version 1.00101", 16:9 com faixas no 1024x768). Antes: gato + "Loading" (`captures/first/shot-60.png`), logo Top Hat (t=100 s).
- Carregamento lento: título só por volta de 130–140 s.
- Título a **13,3 fps** (medido pelo runtime, `XX_FPS`); no carregamento 3–20 fps.
- RSS 1,08 GB (t=45) → **1,23 GB** (t=140). Cabe no RG43H (2 GB); no R36S (1 GB) não.
- Áudio: 2 `audout` 48 kHz S16 abertos, ALSA consumindo, com underrun ~4% por intervalo; **ninguém ouviu ainda**.
- Botões injetados (A 110 s, START 125 s, A 132 s) chegaram antes do título: não testam o menu.
- Imagem: só por captura; **falta o doster00 ver**.

## Próximos testes
1. Entrar no jogo: injetar A/START depois de ~150 s, captura a cada 10 s.
2. Ritmo: `perf record` na thread principal no título (13 fps) — descompressão BZ2+QOI? draw? Ver `references/performance.md`;
   experimentar `AGG_FLUSH_EVERY`-like se o custo for por draw no Mali (o remendo do Aggelos não foi copiado).
3. Carregamento de 130 s: medir onde (CPU na thread de carga, leitura do RomFS, `XX_GPA`/shaders).
