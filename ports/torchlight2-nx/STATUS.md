# Torchlight II (Switch) — estado

Port novo, começado do zero em 07/12/2026 (sem herdar nada de `ports/torchlight2`). Alvo: **R36S** (RK3326, 1 GB,
dArkOS, ark@${CONSOLE_IP}, glibc 2.41, Mali-G31 r13p0). Rota: execução nativa AArch64 dos NSO + HLE + NVN → GLES 3.2.
Estudo: `ESTUDO-NVN-GLES32.md`.

## Resumo (07/12/2026)
| Fase | Estado | Evidência |
|---|---|---|
| A: rtld+main até `nvnDeviceInitialize` | **rodou no aparelho** | `captures/logs/probe-a2.log` |
| B: clear + present com imagem | **rodou no aparelho, readback com imagem** (falta o usuário ver na tela) | `captures/logs/b27.log`, `captures/frames/b27-frame1.png` |
| C: shaders (FixedFunction) | **rodou no aparelho: título depois da abertura com imagem e cores certas no readback** (falta o usuário confirmar na tela) | `captures/logs/c4.log`, `captures/frames/c4-frame960.png` |
| D: sair do título (skin compute na CPU, DisconnectNpad) | **menu principal (cena 3D) alcançado sozinho**, mas sem textura e a ~2 q/s | `captures/logs/d4.log`, `captures/frames/d4-frame1800.png` |
| E: texturas BC + desempenho | **menu com textura certa no readback; 510 → ~300 ms por quadro (~3,3 q/s)**, 160 s estável (falta o usuário ver na tela) | `captures/logs/e17.log`, `captures/frames/e15-frame780.png` |
| F: entrada e menus | **texto/UI visível (patch 39); + → Main Menu → New Character → New Pet por TL2_INJECT** (patches 40–42); personagem com pele preta | `captures/logs/e29.log`, `captures/frames/e29/` |

## Como compilar e testar
- Base: fonte GPL3 do 20XX → `PortCompat/research/switch-terminator2d-20261024/source/{native,framework}` (carregador T2 com
  NVN real), cópia intacta em `src/20xx-base/`. O 20XX em si é GL por ganchos, não NVN: por isso a base é o T2.
- `python scripts/prepare_tl2.py gamedata build/guest --native-src src/20xx-base/PortCompat/research/switch-terminator2d-20261024/source/native --romfs-json build/romfs.section.json`
  → `.seg`, `image_table.h`, contratos, `nvn_entries.inc` (413 entradas; `nvn_unrouted.txt` = 107 sem rota, nenhuma usada pelo main).
- `bash scripts/rebuild_probe.sh <nome> [s]`: WSL (`build_tl2.sh`: zig cc, glibc 2.27, stubs de link) → scp → `probe.sh` → log em `captures/logs/`.
  `build_tl2.sh` apaga o binário antes e falha em `BUILD_FAILED_*` (antes uma falha silenciosa reenviava o binário velho).
- Ajustes sobre o fonte: **`scripts/patch_stage.py`** (25 patches ancorados e conferidos, cada um comentado) + `src/tl2/*.h`.
- RomFS: `scripts/romfs_build.py` monta `romfs.section` no aparelho a partir da pasta `romfs/` (2018339712 B, 257 arquivos;
  arquivos ≥ 1 MiB alinhados em página para permitir mmap). Pasta `/roms/ports/torchlight2-nx/{bin,data,tools,reports}`.
- `scripts/memtrace.sh` (no aparelho; kernel 4.4 sem smaps_rollup) soma `/proc/pid/smaps` e lista as maiores regiões.
- `scripts/nvn_slots.py` + `build/dis/{slots,uses}.sh`: slot da tabela NVN do main → nome, e quais nomes o main usa.

## Fase A (probe-a2)
`GRAPHICS_ENTRY nvInitializeGraphics` → `nvnBootstrapLoader` → `NVN_CALL nvnDeviceInitialize caller=main+0x199e4c8`;
SDL KMSDRM 640x480, `Mali-G31 OpenGL ES 3.2 v1.r13p0`. Heap pedido: SVC 0x1 `0x55800000` (com orçamento 1536 MiB).
Serviços: lm, apm, appletOE, aoc:u, pctl, time:u, set, nifm:u, bsd:u, fsp-srv, nvdrv, vi, audout:u, audren, friend, audin:u.
Lista nome→original de 402 funções resolvidas: `build/tl2_nvn_resolved.txt`.

## Fase B — o que foi preciso (b1…b27)
- SDK 8.2: layouts de SamplerBuilder/TextureBuilder/WindowBuilder medidos; RGBA8 2D sem flags = block-linear (GOB 16)
  com alinhamento 0x200 (o SPLASH.XTX confere o tamanho 0x870000); counter 0x10; textura no pool a 0x200.
- DrawTexture real (`src/tl2/tl2_draw_texture.h`): decodifica block-linear do pool e faz `glBlitFramebuffer` no alvo.
- ReadTexels + conversão para linear de textura 8x8 que o Ogre trava (lock/unlock) (`src/tl2/tl2_texels.h`).
- BindTextures, Push/PopDebugGroup roteados; BindProgram com máscara 0x1f aceito (só VS+FS).
- HLE: GetPseudoDeviceId, GetDesiredLanguage (`TL2_LANGUAGE`, padrão en-US), audin:u vazio, friends 10100/10101 vazios,
  aoc 3 vazio, `IsSaveDataExisting` de outro app (0x0100111010068000) → `0x7d402` (não existe).
- **Memória**: o jogo lê o `PAKS/DATA.PAK` inteiro (1,15 GB) num pedido → vira `mmap` MAP_PRIVATE|MAP_NORESERVE do
  `romfs.section` (cache limpo, só 22 MB residentes); orçamento informado ao jogo 3072 MiB (heap NORESERVE); zram +
  política de VM do Infernax (`dist/tl2-nx/memory-reserve.sh`, sem alteração) e piso T2 48 MiB no lançador de sonda.
  Pico medido até o splash: ~540 MB anônimos (heap do jogo 238+87+59, BSS do main 73), MemAvailable ~150 MB.
- b27: `TL2_DRAW_TEXTURE_UPLOAD id=9 1920x1080` → `NVN_PRESENT_PIXELS frame=1 nonblack=307017 status=PIXELS`;
  captura do readback no aparelho = arte do título, orientação correta (esticado 16:9→640x480, falta perfil 640x360).
  Quadros 2+ pretos: as cenas seguintes usam shader (pendentes) e o guarda `NVN_PRESENT_BLACK` para após 120.

## Fase C — shaders (c1…c4, 07/12/2026)
- **Achado**: cada `.NVN` em claro traz, além do `!!SPA`, o assembly `!!NVvp5.0/!!NVfp5.0` (com `#var` = locais de atributo
  e offsets dos uniforms) e o **fonte GLSL 430 original + includes** no bloco `#MSDB` (SOURCE_FILE/INCLUDED_FILE).
  Nada de tradutor SASS: o fonte do jogo vira GLSL ES trocando só o include de plataforma.
- `scripts/nvn_extract_src.py` (extrai fonte/includes/NVasm/SPA para conferência) e **`scripts/nvn_glslc_to_gles.py`**
  (gerador): `Include_Switch.console` → `src/tl2/shaders/Include_Switch_gles.console` (GLSL ES 3.20: varyings por nome,
  UBO com binding = índice NVN, samplers sem binding), `cpp` + `glslangValidator` no WSL (cada estágio e cada par VS/PS
  ligado com `-l`), correções int→float em `src/tl2/shaders/fixups.py` (4 regex). Saída `build/guest/nvn_shader_sources.h`
  no contrato do T2 (sha256 de código e controle 0x850, atributos do `#var`, samplers no banco 14). Rodar: `bash scripts/gen_shaders.sh`
  (o build falha com `BUILD_FAILED_NO_SHADER_CATALOGUE` sem ele). 53 programas (52 FixedFunction + POSTVS), 0 falhas.
- Lado C: `src/tl2/tl2_shaders.h` (casamento por hash no SetShaders; não casado segue pendente e imprime os hashes),
  `src/tl2/tl2_ubo.h` (por bloco ativo, cópia da faixa NVN ligada para um UBO; reflexão por `glGetActiveUniformBlockiv`),
  `src/tl2/tl2_swizzle.h`; patches 9 (refeito), 26–29 em `scripts/patch_stage.py`.
- c1: `TL2_SHADER_MATCH id=97 FIXEDFUNCTIONVS_T0 + FIXEDFUNCTIONPS_T0`, link ok no Mali, 5 blocos UBO; parou em
  `NVN_RENDER_DESCRIPTOR_INVALID 0x13e008ef` = handle no formato do NVN real (textura bits 0–19, sampler 20–31) montado
  pelo jogo → patch 27 normaliza no BindTexture.
- c2: 1.443 quadros em 120 s sem parada; título desenhado pelo shader, mas **vermelho virava azul** (o usuário viu na tela).
- c3 (`TL2_TEXTURE_BUILDER`): a arte (ids 89–94, 1920x1080 block-linear 0x41) é RGBA8 com **swizzle 4,3,2,5 (BGRA)**; o
  decode block-linear do T2 não aplicava swizzle (os caminhos linear/WriteTexels/cópia aplicam) → patch 29.
- **c4**: binário `a884702a…`; quadro 960 = tela título com cores originais (`captures/frames/c4-frame960.png`), 1.442
  quadros em 120 s, `nonblack=307017`. Ainda pendentes: `skin1..4_c` (compute, controle 0xe48–0x13b0; nenhum draw os usa
  até aqui) e POST* (cifrados no disco, chegam decifrados em runtime; nenhum apareceu até o título).
- Ferramenta: `scripts/ppm2png.py` converte os dumps `data/nvn-frame-ppm-*.bin.gz` do aparelho em PNG sem PIL.

## Fase D — sair do título (d1…d5, sessão anterior, registrado em 07/12/2026)
- Patches 30–31 (`src/tl2/tl2_compute.h`): BindProgram de compute (máscara 0x20, skin1..4_c) não mexe nos estágios
  gráficos; BindStorageBuffer/DispatchCompute entram na fila e a reprodução executa o skin em C, na ordem dos draws.
  `TL2_COMPUTE_SKIP=1` = no-op; `TL2_SHADER_DUMP=1` despeja a memória em volta do controle dos pendentes.
- Patch 32: hid 107 DisconnectNpad (chamado ao entrar no menu) = sucesso sem efeito.
- `dist/tl2-nx/inject.py` + `TL2_INJECT="seg:botões:ms[:cada:até]"` no `run-probe.sh`: botões pelo socket do
  `COTM_INPUT_DIAGNOSTIC`. d2–d4 recusaram conexão (socket velho em /tmp); corrigido (rm antes), **ainda não usado**.
- d4: o menu (cena 3D) aparece sem nenhum botão, só geometria iluminada a ~450 ms por quadro.

## Fase E — texturas e desempenho (e1…e17, 07/12/2026)
Lição geral em `D:/Projetos/claude/port-knowledge/entries/t2-nvn-texturas-bc-e-sincronizacao.md`.
- **Sem textura** = o jogo compara o GetStorageSize/Alignment do NVN com o gravado no arquivo (main+0x1996168/+0x1997544)
  e desiste da textura se diferir; o BC block-linear saía arredondado a 4096 em vez de 0x200 → patch 33.
- **RAM**: Mali-G31 sem S3TC; RGBA8 cheio dos 15 atlas BC3 2048² = 240 MiB (e1/e2 param no piso). `src/tl2/tl2_bc_upload.h`
  (patch 34): decodifica, reduz pela metade, sobe em 565/5551/4444 (`TL2_TEX_LOD=1`, `TL2_TEX_MIN=128`, `TL2_TEX_16=1`).
  e3: 150+ texturas = 41 MiB de GL (RGBA8 seria 326). Piso `T2_MEMORY_FLOOR_MIB` padrão agora 12 (24 parou na carga na e16).
- **Desempenho** (menu, ms por quadro): d4 ~450–510 → e4b 440 (produção do Infernax, contador sem glFinish) →
  e6 430 (patch 35, stubs TLS com offset grande: `tls_trap_reads` 9,4 M → 0) → e7 380 (anel de UBO `src/tl2/tl2_ubo.h`
  + patch 36 getenv) → e10 349 (patch 37, espera privada por thread) → e14 318 (patch 38, SleepThread rápido e sem broadcast
  em mutex/chave) → e15/e17 ~300 (`dist/tl2-nx/port_clocks.py` do Infernax, ligado no `run-probe.sh`).
  Padrões agora em `run-probe.sh`; `probe.env` só sobrescreve. `COTM_ASYNC_FRAME=1` para (exige ANIMAL_WELL_SHADERS).
- Estado e17: replay ~140 ms de CPU/quadro (~450 draws), thread GL ociosa ~150 ms esperando o jogo (jogo e replay em série).
  R36S chega a 82–83 °C com sondas seguidas (guarda térmica do port_clocks recua GPU/CPU).
- Ferramentas: `scripts/perf_probe.sh`, `perf_g.sh` (rodar com nohup no aparelho), `strace_probe.sh`, `strace_tid.sh`,
  `build/dis/find_slot.sh <página> <offset>` (quem usa um slot NVN no main).

## Fase F — entrada e menus (e18…e29, 07/12/2026)
- e18: A injetado chega ao anel HID (`HID_SAMPLE buttons=0x1`, FullKey e Handheld), sem efeito: a tela pedia **+**, e o texto não aparecia.
- **Texto invisível** (e19, `MOMO_TEXTURE_STATS=1 MOMO_TEXTURE_STATS_AFTER=420`): atlas de fonte R8 1024² com swizzle RRRR subia
  como (R,0,0,0), alfa 0. No modo ZERO_ZX_GAME o upload de R8 usa identidade e conta com um wrapper de amostragem do Animal Well
  que os shaders do TL2 não têm → **patch 39** aplica o swizzle real no upload. e20: "PRESS + TO PLAY" visível.
- e21: + (0x400) → **Main Menu** (~12 q/s; "Start Game" desabilitado sem save). Ordem: Start, Multiplayer, New Character,
  Change, Manage, Credits, Settings → 2× baixo (0x8000) + A = New Character.
- **Patch 40**: flags 0x108 (COMPRESSIBLE|DEPTH16_PREFER_FAST_CLEAR) admitidas. **Patch 41**: DEPTH16 (NVN 0x32) =
  `GL_DEPTH_COMPONENT16`. **Patch 42**: sampler com recurso extra admitido e registrado (`TL2_SAMPLER_ADMIT`: só lod-bias=-1).
- e27: **New Character** (nome padrão "Dodie", sem teclado), ~450 ms/quadro, **pele do personagem preta** (armadura com textura).
- e29: 7× baixo + A em Continue → **New Pet** (~10 q/s). Os A seguintes mexeram em "Appearance"; próximo: baixo até Continue,
  depois dificuldade/abertura.
- Injeção por tempo é frágil (título varia ±10 s; aperto de 300 ms às vezes conta 2×). Funciona: + repetido a cada 4 s, apertos
  de 120–150 ms no menu leve e 400 ms com 3 s de intervalo nas telas pesadas (ver `probe.env` da e29). Melhoria barata:
  sincronizar o `inject.py` por uma linha do log em vez do relógio.
- Binário e29: patches 39–42 (`build/bin/tl2-nx`). Faltam desta lista os objetivos de desempenho (sobrepor jogo/replay,
  custo por draw, ZERO_RENDER_SCALE=4): **não medidos nesta sessão**.

## Próximo
1. usuário ver o menu na tela física (readback e15/e17 certo). O ES do R36S está parado (já estava ao retomar).
2. Entrada: seguir de New Pet (baixo até Continue + A) até o jogo; medir q/s **dentro do jogo** antes de investir em desempenho.
   Pele preta do personagem: ver textura/shader do material de pele (MOMO_TEXTURE_STATS na tela de criação).
3. Desempenho, por ordem de custo: (a) sobrepor jogo e replay (hoje em série; ver por que a thread GL espera ~150 ms);
   (b) custo por draw no replay (~0,3 ms: `nvn_render_draw_inner`, Mali); (c) `ZERO_RENDER_SCALE=4` (render 640x360;
   precisa admitir profundidade 0x34 em `zero_render_scale_layout`); (d) threads de trabalho do jogo ainda fazem polling
   com SleepThread 10–100 µs (sinal por chamada) — um stub direto sem sinal seria o próximo corte.
4. Perfil 640x360 com faixas (hoje estica 16:9 → 640x480).

## Regras deste port (atualizadas 07/12/2026)
- **Sempre o caminho mais barato**: o que já existe no 20XX (fonte GPL3) ou no Infernax é usado como está; só melhorar
  o que for necessário. Nosso adaptador sai GPL3 com fonte.
- Zram/swap **liberados** (pode usar o `memory-reserve.sh` do Infernax); ainda assim cortar RAM onde for barato.
- Nada de dados do jogo, NSP ou chaves no pacote. `captures/frames/` tem quadro do jogo: só local, nunca no pacote.

## RG43H — instalado no cartão (07/12/2026 noite), não testado
- `ports/torchlight2-nx` (bin `b80d57e5`, segmentos do R36S) + lançador `Torchlight II (GLES).sh` (cópia em `dist/tl2-nx/`;
  = `run-probe.sh` sem limite de tempo nem injeção, Select+Start por `exitwatch.py`, log em `ports/torchlight2-nx/log.txt`).
- **Atenção:** `gamedata/romfs/PAKS/DATA.PAK` deste port (md5 `ae6847d1`) **difere** do usado no R36S (`1a0d6b78`, o de
  `ports/torchlight2/gamedata/switch/romfs`), mesmo tamanho. O `romfs.section` do cartão foi montado da pasta do torchlight2
  e bate com o do R36S (md5 `d920c9a8`). Origem da outra cópia não investigada.
