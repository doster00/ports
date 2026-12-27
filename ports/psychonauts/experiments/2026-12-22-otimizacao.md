# Otimização no R36S — 22/12/2026 (agente)

Meta do usuário: 30 fps estáveis no acampamento. Base: v11 (sha 126279c6…73b79, commit c5617ce).
Cena padrão: `scripts/o-camp.sh TAG "VARS"` = warp `PSYNX_LUA_AT=600:LoadNewLevel('CAMA')`, B (tecla `a` do
psy-inject = BTN_SOUTH) de 165 a 235 s, 420 s, console resfriado a ≤66 °C antes (`psy-cool.sh`), resolução do
cartão (`conf/internal-res` = 480x360). Binário de teste por `PSY_BIN` (lançador novo, linha `BIN=`).

## Leitura do upstream (SPEED_PLAN, build Switch)

- Switch: camp 36–40 fps, pontos pesados 25–28 (thread do jogo 31–36 ms); ganhos vieram de SSE (29→40) e das
  "fast functions" (~1.000 funções com registradores e pilha x87 em locais: −21–24% onde aplicadas). PGO treinado
  em 48 fases; LTO opcional (`--lto`). Plano futuro: x87 ≈ 1/4 das operações do código do jogo no camp; camada D3D
  ~8% da thread do jogo; funções setjmp em -O0 ~3%.
- Diferenças do build Linux (c5617ce) para o do Switch, achadas aqui:
  - TLS: os registradores do convidado na forma lenta são thread-local; Switch usa `-ftls-model=local-exec
    -mtls-size=12`; o Linux usava o padrão (movz+movk por variável, offsets presos em registradores salvos).
    Numa unidade (unit-005ac000): −3,5% de instruções com `-mtls-size=12`.
  - O GCC cruzado do Ubuntu liga por padrão `-fstack-protector-strong`, `-fstack-clash-protection`,
    `_FORTIFY_SOURCE=3` e PIE (721 funções com canário no v11). Efeito no tamanho: ~0,1% (pequeno).
  - PGO estava proibido no alvo ("clang"), mas o C já é do GCC (a64cc) → liberado (libgcov.a ligado por nome,
    porque o link é do clang). LTO segue fora: o link era clang+lld, que não lê o IR do GCC (no modo `--fast` o link passou a ser GNU ld, ver v13; LTO não foi tentado — o gargalo medido não é o código gerado).
  - `-O3` ≈ `-O2` no tamanho (o pipeline só aceita O0/O2).

## Experimentos

### v12 (sha 29ef686a…2323): amostrador de CPU aarch64 + sondas de teto (só diagnóstico)
- `runtime/d3d9/cpu_sampler.c` agora roda no aarch64: timer de CPU por thread (`CLOCK_THREAD_CPUTIME_ID`, 1 kHz),
  thread do jogo e render (tag 1), `PSYNX_CPU_PROFILE=ARQ`, `PSYNX_CPU_PROFILE_FROM=N`, `ARQ.maps`.
  Simbolizador `scripts/psy-prof.py PROF BINARIO [top] [LIBDIR]` (libs do console em `build/r36s-libs/`).
- `PSYNX_PROBE=scissor` (todo draw recortado a 1 px) e `PSYNX_PROBE=nodraw` (sem glDraw*): imagem inválida.
- Lançador: `PSY_BIN` escolhe outro binário (teste sem trocar o padrão).

| teste (480x360, camp câmera aberta) | ms/quadro | jogo CPU | espera desenho | render ocupada (CPU / swap) | CPU MHz | GPU | °C |
|---|---|---|---|---|---|---|---|
| p1 v12 + perfil | 150,2 | 109,5 | 30,2 | 122,2 (78,3 / 33,1) | 1008 (térmico) | 400–520, load ~100% | 78–81 |
| p2s v12 scissor | 134,3 | 101,6 | 28,1 | 84,0 (82,4 / 2,5) | **1296 fixo** | load 0–6% | 77–80 |
| p3n v12 nodraw | 100,5 | 96,5 | 0,4 | 22,4 (41 / 1,3) | 1296 fixo | 0% | 77–79 |

- **Teto da thread do jogo: ~97 ms de CPU a 1296 MHz** (p3n, sem desenho nenhum) → ~10 fps no camp aberto,
  mesmo com GPU e driver de graça. 30 fps (33 ms) pediria ~3x menos CPU no código do jogo.
- Com a GPU parada (scissor) a CPU fica em 1296 MHz: o `power_allocator` (soc-thermal, trip 70/85 °C,
  sustainable_power 750) tira clock da CPU quando a GPU trabalha.
- Mesmo com a GPU sem trabalho (p2s) o jogo espera ~28 ms/quadro: são **pontos de sincronia** (chamadas que esperam
  a resposta da thread de render e, com isso, o fim de todos os draws na fila), não a GPU.
- Perfil p1, thread do jogo (44.990 amostras): 60,4% código traduzido (sub_*), 26% runtime/host
  (`cpp_service_body` 4,7%, `psychonauts_dinput_call` 3,8% = chamada indireta por registrador → `recomp_lookup`,
  `cpp_di_owner` 3,1%, `cpp_service` 1,5%, `cpp_d3d9_state_call` 1,4%, `lock_manual_lookup` 1,1%,
  `cpp_vec4_transform` 1,0%, `sound_lookup` 0,8%), libc 8,3% (≈ memcpy/memcmp: cada draw copia ~7,8 KB de
  `PsychD9Draw` duas vezes), libvorbis 2,2%, vDSO 1,7%. Função traduzida mais quente: 2,45% (perfil achatado).
- Perfil p1, thread de render (30.739): libmali 72%, libc 11,9%, `draw_entry` 7,5%, `upload_constants` 2,2%.
  Contadores do host (diag1): ~560 draws/quadro, ~68 µs por glDrawElementsBaseVertex, uniforms ~11 ms, uploads
  de buffer só ~1,2 ms/quadro; `TARGETS_SET` ~84/quadro; `BUFFER_CREATE` ~4/quadro (DrawPrimitiveUP), síncrono.

### v13 (sha 41578002…5781): flags rápidas (`tools/linux/build_game.py --fast`)
- `-ftls-model=local-exec -mtls-size=12 -fno-stack-protector -fno-stack-clash-protection -U_FORTIFY_SOURCE`; link
  com GNU ld (`-fuse-ld=bfd`): o lld 21 recusa a relocação R_AARCH64_TLSLE_ADD_TPREL_LO12 (550) que `-mtls-size=12`
  gera ("unknown relocation (550) against symbol g_esp"). Binário: 6,44 M → 6,25 M instruções (−3%), canários 722 → 22.
- p4 (v13 + perfil): 153–158 ms, jogo 106–110 ms CPU, espera 37 ms, render 126–128 (79 CPU / 33 swap), CPU 1008–1296.
  Contra p1 (150 ms, jogo 109,5): **dentro do ruído** (−2% na CPU do jogo, quadro igual). Mantido (não piora,
  é o que o build do Switch usa), mas não é o gargalo.

### v14 (sha f1e527fc…83f3): esperas por tipo + pool de buffers UP + draws com faixa de índices
- Log novo a cada 60 quadros: `waits by kind (ms/frame, calls/frame)`.
- **p6 (v14 com `PSYNX_UP_POOL=0 PSYNX_DRAW_RANGE=0` = comportamento do v13): 152–156 ms; `waits by kind: op21 35,8/4,1`**
  → toda a espera do jogo (~36 ms/quadro) é `BUFFER_CREATE` dos DrawPrimitiveUP (3–4 por quadro): cada um espera a
  thread de render esvaziar a fila inteira (todos os draws já enfileirados + swap).
- Correção: pool de buffers UP (`runtime/guest/window_host.h` + `d3d9_frame_fixture.h`): classes de 256 B a 64 KiB
  (potências de 2), 4 buffers por classe usados em rodízio, upload do buffer inteiro (vértices no início); liberados
  antes de soltar device/janela, esquecidos num device novo. A ordem upload→draw no mesmo buffer é garantida pelo GL.
  `PSYNX_UP_POOL=0` volta ao caminho antigo. Mais `glDrawRangeElementsBaseVertex` com [mín, máx] varridos pelo
  convidado (`PSYNX_DRAW_RANGE=0` desliga).
- **p5 (v14 padrão): 138–143 ms (−9%), espera 0,0**; jogo 120–124 ms CPU (subiu: as duas threads agora rodam juntas,
  disputam L2/memória e o orçamento térmico, CPU mais em 1008–1200); render 133–136 ocupada (83 CPU / 35 swap) →
  **o gargalo passou a ser a thread de render**. Imagem: captura não saiu (faltou `PSYNX_FRAME_DIR`) → validar no próximo.

### v16 (sha aee0601e…4d72): fila compacta + cache de bind de textura
- `psych_d9_host_draw` enfileira só as linhas de constantes de VS que o shader lê (`stage_vs_rows`, preenchido na
  criação do shader) e o stage_state só sem pixel shader (`PSYNX_DRAW_COMPACT=0` desliga); o render pula
  glActiveTexture/glBindTexture repetidos dentro do mesmo passe (`tex_epoch`, `PSYNX_TEX_CACHE=0` desliga).
- q1 (v16 completo + DRAW_PROFILE): 134–136 ms; jogo 116–118; render 130–132 ocupada (81–82 CPU / 35 swap), 80 °C, CPU 1008.
- q2 (v16 com `PSYNX_DRAW_COMPACT=0 PSYNX_TEX_CACHE=0 PSYNX_DRAW_RANGE=0`): 140,0–140,7 ms; jogo 121,5–122; render
  135–139 (86–88 CPU / 35 swap) → as três juntas: **−4% no quadro, −6 ms de CPU no render**.
- q3 (v16 completo + capturas a cada 500 apresentações): 135,7–136,8 ms (render 79–80 CPU). Capturas q2×q3: 0–1% de
  pixels diferentes (animação); quadro 500 (título) igual, só os créditos em outra posição → **imagem validada**.

### v17 (sha bb029b94…84e4): v16 + `--fast --pgo-use` (GCC PGO)
- Treino pgo1: v15t instrumentado (`--pgo-train`), 620 s no console (título → camp com eixos injetados), quadros de
  183–220 ms; 3161 `.gcda` (14 MB) em `/home/ark/psypgo/<caminho absoluto do objeto>`; trazidos para
  `~/work/psychonauts-nx/build/pgo/pgo1` (mesmo layout; `-fprofile-dir` acha). Arquivo: `pgo/pgo1-v17.tar.xz`.
- 1.º build falhou: `d3d9_host.c: Missing counts for called function draw_gl … [-Werror]` (o fonte mudou no v16 depois
  do treino) → tirei só `d3d9-d3d9_host-linux-arm64-O2.gcda` (vai para `build/pgo/removed/`); 2.º build ok em 682 s.
- **q4 (v17 + capturas): 121,7–124,3 ms (−10% contra q3)**; jogo 103–108 CPU; render 122–124 ocupada (74–77,5 CPU /
  35 swap); 81–83 °C, CPU 1008. Capturas q3×q4: 0–1% exceto 500 e 2500, que são tempo (quadros mais rápidos → a
  câmera de chegada no camp cai em outro ponto); vistos, imagem correta → **v17 = melhor estável**.
- q5 (v17 + `PSYNX_INTERNAL_RES=320x240`): 121–123,6 ms, swap 27 ms (era 35), render 80–81 CPU; jogo 104–106 →
  **igual ao 480x360**: o limite é a thread do jogo. Descartado; padrão segue 480x360.
- q6 (v17 + `PSY_GPU_MAX=400000000`): 130–132,5 ms, swap 43 ms, jogo 92–97 CPU + 23–26 de espera; CPU continuou em
  1008 MHz a 79–82 °C → limitar a GPU não devolveu clock à CPU. Descartado.

### Instalação e teste final (22/12 ~12:20)
- Cartão: `psychonauts.aarch64` = v17 (bb029b94…84e4); anterior guardado em `psychonauts.aarch64.v11` (126279c6…).
  Pacote local: binário + SHA256SUMS + README atualizados (lançador sem mudança, igual ao do cartão).
- Teste final sem variáveis (lançador padrão, conf internal-res 480x360): 124,6–127,9 ms; jogo 104,5–108 CPU; render
  76–80 CPU / 35 swap; pior quadro 147–155 ms; 79–81 °C, CPU 1008. Saída limpa: ES ativo, volume 40%, governadores
  ondemand/simple_ondemand/dmc_ondemand; cpumax lido 1008000 logo no fim (térmico), 1296000 minutos depois; GPU
  max_freq 520 MHz = valor de antes.

### Resumo
| Versão | Mudança | ms/quadro (camp aberto) | jogo CPU | render CPU / swap |
|---|---|---|---|---|
| v12 | base com amostrador | 150 | 110 (+30 espera) | 78 / 33 |
| v13 | --fast | 153–158 (ruído) | 106–110 | 79 / 33 |
| v14 | pool UP + faixa de índices | 138–143 | 120–124 | 83 / 35 |
| v16 | fila compacta + cache de textura | 134–136 | 116–119 | 80–82 / 35 |
| v17 | PGO | **122–124** (final 125–128) | 103–108 | 74–78 / 35 |
Teto: thread do jogo sem GPU 96,5 ms a 1296 MHz (~10 fps). 30 fps estáveis no camp aberto não é alcançável por build
ou configuração; exigiria cortar ~2/3 da CPU do código traduzido.

## Sessão 2 (22/12 tarde): onde está a CPU da thread do jogo

### Leitura do código (sem teste)
- Despacho já otimizado no upstream: chamadas indiretas por tabela plana (`recomp_dispatch_init`/`bulk_dispatch_init`)
  + cache de 4096 entradas em `lock_manual_lookup`; importações com cache por token (`process_lookup_host`, aridade e
  "respondido" memorizados em `cpp_service_body`); objetos COM por hash + último objeto (`cpp_di_owner`). Fast functions
  (974) e frame shadows (273) do Switch **já entram** no build Linux (`regenerate_game.py` aplica sem olhar o alvo).
- Preset "performance" (sem sombras/AdvancedShading/FSFX/FSAA) já é o padrão sem `DisplaySettings.ini`
  (`runtime/linux/linux_main.c:435`).
- Perfil por instrução (r1) em `cpp_service_body` e `psychonauts_dinput_call`: plano, sem laço quente; o segundo traz
  embutida a montagem do draw (varredura min/max de índices, cópias de estado). Custo = volume de chamadas.

### r1 (v17 + amostrador): 137–142 ms, jogo 110–115 (amostrador custa ~10%). Perfil como o p1: traduzido 62%, host 24%
  (`cpp_service_body` 5,0, `psychonauts_dinput_call` 3,8, `cpp_di_owner` 2,9, `cpp_service` 1,4, `lock_manual_lookup` 1,3,
  `sound_lookup` 0,9), libc 7,7%. Mais quente traduzida: `sub_00696690` 2,1%.

### Opções internas do jogo pelo Lua (sem rebuild)
- `DebugHookVars` (Lua, 0x5721C0 → 0x572220) = `DebugHookVars(modo, 'Nome', valor)`: modo 1 define (valor ≠ 0 → 1),
  2 alterna, outro só lê; devolve o valor. Tabela de ~150 flags em `[0x78BC20]+0x2C+offset` (lista extraída do C
  traduzido: Show*/Debug*/Camera*/SoftwareVerts/LazyUpdateParticles…; `minfps`/`maxfps` = +0x114/+0x110 em ms).
  Chamada errada `DebugHookVars('ShowScene',0)` (s1) não faz nada → serve de referência.
- **s1 (v17, referência, sem amostrador): 122–126 ms, jogo 99–104 CPU, render 72–77 CPU / 35 swap, CPU 1008 MHz, 80 °C.**
- **s1b `DebugHookVars(1,'ShowScene',0)`: 25–26 ms/quadro, jogo 23,5–24,5 ms CPU** (render 2 ms; CPU 1296 MHz, GPU parada,
  75 °C). → a simulação inteira cabe em ~24 ms; **~75 ms por quadro são o jogo percorrendo/enviando a cena**
  (~560 draws → ~130 µs de CPU da thread do jogo por draw, entre código traduzido e camada D3D). O alvo é o custo por
  objeto desenhado (menos objetos ou objeto mais barato), não a simulação.
- s2 `ShowReflections=0`: 123,7–126,5 ms, jogo 103–106 → igual (reflexos não pesam nessa vista).
- v18 (sha 2c182bbb…1030): `PSYNX_LUA_AT="P1:chunk|P2:chunk|…"` (até 16 passos, `d3d9_frame_fixture.h`), para medir
  várias opções numa execução; análise por passo em `scripts/psy-steps.py LOG`. A pasta do `PSYNX_FRAME_DIR` tem de
  existir antes de o jogo abrir (senão "frame capture off": m1 ficou sem capturas).

### m1 (v18, 870 s, cada passo alterna uma categoria e desfaz a anterior; ms/quadro médios de 4 linhas de 60 quadros)
| passo | quadro | jogo CPU | render CPU |
|---|---|---|---|
| referência | 130,4 | 107,5 | 79,2 |
| ShowCharacters | 131,6 | 107,2 | 80,0 |
| ShowParticles | 131,8 | 105,2 | 79,5 |
| ShowDistantGeometry | 131,1 | 109,5 | 79,5 |
| ShowDetailMaps | 129,8 | 108,8 | 78,5 |
| ShowShadows (alternar = **ligou**) | 138,8 | 115,7 | 86,7 |
| ShowDecals + ShowDynamicDecals | 132,0 | 110,3 | 80,5 |
| Glare/Halos/Auroras/Auras (alternar ligou algo) | 142,8 | 116,7 | 92,0 |
| ShowSprites | 131,9 | 111,2 | 80,6 |
| ShowTransparent | 132,4 | 111,5 | 81,0 |
| ShowSkyBox + ShowWater | 132,2 | 110,7 | 81,7 |
| ShowDynamicLights + ShowPerPixelLighting | 129,6 | 109,4 | 79,0 |
| LazyUpdateParticles | 133,7 | 113,2 | 82,3 |
| CameraHighResSim (alternar = **ligou**) | 224,2 | 202,3 | 81,4 |
→ nenhuma categoria `Show*` barateia a cena (todas no ruído). O custo está na geometria do nível em si.

### m2 (v18, 720 s, passos cumulativos, CPU 1008 MHz e 80–81 °C em todos; capturas em `captures/r36s/m2/frames/`)
| passo | quadro | jogo CPU | render CPU / swap | imagem |
|---|---|---|---|---|
| referência | 124,2 | 108,1 | 79,6 / 35,1 | frame-003600 |
| SetDetailCullingRange(0.02,0.01) | 117,9 | 105,3 | 74,8 / 32,9 | |
| (0.05,0.02) / (0.1,0.05) / (0.2,0.05) | 117–123 | 105–109 | 74–79 | frame-004800 igual |
| **SetViewportFarZ(8000)** | **101,0** | 88,7 | 58,8 / 34,0 | frame-005100: quase igual (parte do morro do fundo vira silhueta) |
| SetViewportFarZ(4000) | 62,8 | 57,6 | 27,8 / 12,5 | frame-005400: somem rochas/floresta do fundo, fica o céu |
| SetViewportFarZ(2000) | 53,2 | 48,3 | 20,9 / 9,8 | frame-005700: some a cabana |
| SetViewportFarZ(1000) | 50,8 | 46,7 | 19,8 / 9,7 | |
| SetShaderLOD(1) | 51,5 | 47,1 | 20,0 / 9,6 | (sem efeito) |
→ o plano distante é a alavanca: o jogo percorre e desenha toda a geometria até o far plane (sem corte por distância
  próprio). 8000 = −19% quase sem perda visual; 4000 = 2x mais rápido com perda clara do fundo. Mesmo a 1000 a thread
  do jogo fica em ~47 ms → **30 fps nesta vista não é alcançável** nem cortando a cena (simulação ~24 ms a 1296 MHz +
  cena próxima). Detail culling (`ENTITY_DETAIL_CULLING`) e Shader LOD: ruído.

### v19 (sha ed980179…cae71): teto do plano distante no host
- Plano distante = float em `[[[0x78BC20]+0x1CC]]+0xC` (próximo em +8), gravado pelo Lua `SetViewportFarZ` (0x58F5A0).
  `cpp_far_plane_at_present` (`d3d9_frame_fixture.h`): a cada apresentação, se `PSYNX_FARZ_MAX` > 0 e o valor for maior,
  grava o teto; registra cada valor novo que o jogo põe. Título pede 50000; **CAMA pede 100010**.
- m3 (v19, passos via Lua, CPU 1008, 80–82 °C): 7000 101,3 ms / **6000 93,5** / 5000 84,8 / 4500 69,1 / 4000+neblina 64,5.
  `SetDistanceFogEnable(1)`+`SetDistanceFogRange` sem efeito visível nem no tempo. Capturas `captures/r36s/m3/frames/`:
  6000 (frame-004200) = floresta do fundo vira silhueta escura, natural; 5000 (frame-004500) já mostra o céu no lugar.
- Lançador: `conf/view-distance` (número; 0 = original) → `PSYNX_FARZ_MAX`, **padrão 6000**.
- **f2 (instalado, lançador padrão, sem variáveis): 88,4–90,0 ms no camp aberto (era 125–128 no v17), jogo 77 ms CPU,
  render 49–50 CPU / 35 swap, CPU 1008, 80–81 °C.** Log: "far plane: the game set 100010, clamped". Capturas título
  (frame-000500) e camp (frame-004000) corretas. Saída limpa, ES ativo.

### Resumo da sessão 2
| Versão | Mudança | camp aberto ms/quadro | jogo CPU |
|---|---|---|---|
| v17 | referência (s1) | 122–126 | 99–104 |
| v19 | teto do plano distante 6000 (padrão) | **88–90** | 77 |
| v19 | teto 4000 (opção) | ~63 | 58 |
Limite físico desta vista: simulação ~24 ms a 1296 MHz + cena próxima; a 1000 de distância ainda 51 ms (~20 fps).
30 fps no camp aberto segue inalcançável no R36S; alvo realista 11 fps (padrão) a 16 fps (4000).

## Sessão 3 — 22/12/2026 noite: ritmo por vblank (ideia do Apotheon/Infinitevania)

Sem resultado do usuário sobre a distância → mantida 6000. Commit do v19 autorizado: `5dc4caf` em `linux-platform`
(WSL `~/work/psychonauts-nx` e `upstream/wt-linux`).

`PSYNX_PACING=vblank` em `runtime/linux/d3d9_platform_kmsdrm.c`: espera o contador de vblank do DRM (`/dev/dri/card0`,
crtc 0, 16,68 ms) antes do swap, ioctl repetido em EINTR/EAGAIN; `PSYNX_PACING_LOG=1` = histograma de refreshes entre swaps
(qualquer modo). Cena padrão `o-camp.sh`, 420 s, CPU 1008 MHz, 80–82 °C em todos. Linhas = estado estável do camp.

| Teste | binário (sha) | critério de N | refreshes por imagem (5/6/7) | quadro |
|---|---|---|---|---|
| pa-adapt | v20 9c48d1c2… | adaptive (padrão, vsync off >20 ms) | 45% / 44% / 8% | 94,5 ms |
| pa-vblank | v20 | p80 do fim do swap à chamada seguinte | igual ao adaptive (N=4–5, 1420/3600 atrasadas) | 95 |
| pb-vblank | v20b 7423d27a… | p80 com o swap dentro | 25% / 59% / 15% (N oscila 4↔6) | 99 |
| pc-vblank | v20c 17761df6… | contador: sobe se >20% atrasam, desce se 90% cabem em N−1 | 23% / 60% / 16% (oscila 5↔6) | 99–100 |
| **pd-vblank** | **v20d 74e7f2f5…** | idem + prazo para descer (300→2400 imagens, dobra se a descida falha) | **11% / 72% / 15% (N=6 fixo)** | **~100** |

- Defeitos de medição achados: o swap segura ~34 ms (o Mali termina o desenho dentro dele); com a render thread segurada o
  jogo já tem o próximo quadro pronto, então a "necessidade" medida por quadro subestima a vazão.
- Capturas v20b (`captures/r36s/pb-vblank/frames/`): título e camp corretos. No v20d a captura 4000 não chegou (a 10 fps não
  há 4000 apresentações em 420 s; teste ok).
- pe-conf (v20d + `conf/pacing`=vblank pelo lançador, 300 s): log "ritmo: vblank", camp ~100 ms. pf (v20e + `conf/fps-steady`,
  120 s): "pacing: vblank", título 33 ms.
- v20e (sha 0aaf020c…59c6fe) = v20d + `conf/fps-steady` → vblank (antes pedia `steady`, intervalo de swap 2–4, que o SDL KMSDRM
  ignora: a opção nunca funcionou no R36S). **Instalado como padrão**, com o ritmo padrão inalterado (adaptive); o v19 está no
  cartão como `.v19`, lançador anterior em `/home/ark/Psychonauts.sh.v19-orig`.
- Laço de lógica com recuperação de atraso (item 2 do Apotheon): não verificado; a camada de tempo só entrega o relógio real.
- Mudanças v20 **sem commit** (`d3d9_platform_kmsdrm.c`, `linux_main.c`) aguardando autorização.
