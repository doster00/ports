# lonefungus — instructions for agents

Knowledge base hub: `D:/Projetos/claude`. If you have not read it yet, read `D:/Projetos/claude/AGENTS.md` (rules and recipes).
Reply in the user's language.

## The port
- Jogo: Lone Fungus, Switch **1.0.2** (title 0100B490203C4000, base + atualização v131072), Clickteam Fusion.
- Rota: NSO original no runtime NextOS/PortCompat do 20XX (GPL3), OpenGL NVIDIA → GLES, igual ao Aggelos (`D:/Projetos/ports/aggelos`).
- Console alvo: R36S (Mali-G31, 895 MB, 640x480; desenho em 640x360).
- Dados do jogo (nunca distribuir): `gamedata/`, `build/guest/`, `build/shaders/`; no WSL `~/lf/data`.

## Retomar
1. Leia `STATUS.md`.
2. O R36S é usado pelo usuário: pergunte antes de parar o ES ou abrir o jogo. Instalar arquivos também só com o OK dele.
3. Sintoma conhecido? `D:/Projetos/claude/port-knowledge/INDEX.md`; método em `entries/switch-opengl-runtime-nextos.md`.

## Comandos
| Comando | O que faz |
|---|---|
| `scripts/wsl/extrair.sh`, `preparar.sh` | dump → ExeFS/RomFS → `build/guest` + `romfs.section` |
| `scripts/wsl/build.sh` | compila `build/bin/lonefungus-nx` (WSL, Zig) |
| `scripts/wsl/qemu-test.sh <s> [VAR=v]` | roda no PC sem console; saídas em `~/lf/run-$LF_TAG` |
| `scripts/wsl/par.sh <s> "tag VAR=v" ...` | variantes em paralelo |
| `scripts/wsl/luz.sh` | chega à fase e compara clip control nativo × emulado |
| `python src/tools/shaders.py <dump> <saída>` | (WSL) converte shaders que o GLES não compila |
| `python scripts/empacotar.py testNN` | zip do port e zip do código, recusa dado do jogo |
| `LF_HOST=ark@IP bash scripts/instalar-r36s.sh` | copia para o R36S (não para o ES) |
| `scripts/ciclo-r36s.sh <tag> <s> [VAR=v]` | compila, instala e testa no R36S; resultado em `captures/<tag>/` (`teste-r36s.sh` = só o teste) |
| `scripts/teste-es.sh <tag> <s> "<agenda>"` | abre como o menu do ES e joga pelo evdev (`inject.py`; no R36S o A do jogo é `b`) |
| `captures/keys-fase.txt`, `keys-longo.txt`, `keys-9min.txt` | roteiros de `LF_INPUT` (até a fase; 285 s; 9 min a partir de um save) |
| `LF_PERF_AT=<s>` (`LF_PERF_2=1` = 2.ª thread) | perfil com pilhas; ler com `tools/device/miniperf/{resumo,arvore}.py`. Copie antes `miniperf` para a pasta do port |
| `scripts/desmonta.py`, `sdksym.py`, `refs.py`, `cob.py` | desmontar o main, achar símbolo do SDK, referências, cobertura do qemu |

`src/nextos` é cópia sem edição: toda mudança é substituição de texto conferida em `src/tools/build.py`, com o código em `src/agg/`.

## Chaves (port.env ou ambiente)
`LF_BLOOM_STEP=3` bloom com 10 amostras em vez de 30; `LF_DAT_MMAP=0` lê o `.dat` para a RAM; `AGG_CLIP_CONTROL=0` força a emulação do clip
control; `XX_RENDER_W/H` resolução; `XX_PROF=1` tempo por quadro; `XX_CAPTURE=1` + `touch data/capture.request` → `data/capture.ppm`.
`LF_GLTHREAD=0` GL na thread do jogo; `LF_BATCH=0` sem lote; `LF_SKIP=0` sem pulo de desenho; `LF_EV=0` laço de eventos original; `LF_AUDMS=1` espera original do áudio.
Diagnóstico: `LF_EVSTAT=1`, `LF_BATCHSTAT=1`, `LF_GLTRACE=<s ou função>`, `LF_NVGDIAG=<n>` (este só com `LF_BATCH` ligado).
Só teste: `LF_INPUT`, `LF_FF`, `LF_FF_S`, `LF_AUDIO_DISK`.

## When finished
Before handing over: record in `STATUS.md` whether the presentation rotates on a portrait panel (RG52 720x1280) and how the launcher
handles it (`D:/Projetos/claude/port-knowledge/entries/delivery-package-checklist.md`, item "Panel orientation").

Update `STATUS.md`, the port's line in `D:/Projetos/claude/port-knowledge/PORTS.md` and, if the lesson serves another game,
an entry in `D:/Projetos/claude/port-knowledge/entries/`.
