# Estado do projeto — ZENONIA 1 (Switch) no R36S

- Atualizado em: 23/12/2026 (madrugada)
- Objetivo: rodar a edição Switch pelo menu Ports do R36S, com imagem, som, controle e saves. Fase 1: primeiro quadro por captura.
- Entrada: `<pasta-do-jogo>`, base `01006BE029808000` v0 + update v131072, versão 1.1.1.
  O script `scripts/wsl/preparar-switch.sh` converte NSZ → NSP (`nsz2nsp.py`), confere os hashes e extrai com `nx_extract` e as chaves do console do usuário para `gamedata/switch/` (dados do jogo, nunca distribuir).
- Motor: **Unity 6000.3.21f1 IL2CPP**, NVN (`nvnBootstrapLoader` no `sdk`), `subsdk0` = multimídia, SDK 22 com `main` em ZBIC.
  main build-id `762d8675772a20b77def64025dd0da25`, imagem de 94 MB, bss de 4 MB. RomFS de 40 arquivos e 183 MB (Addressables).
  Versão PC: IL2CPP Windows, sem rota (informação do usuário).
- Rota: T2 NVN→GLES, a preferida no R36S. Usa uma cópia do runtime `native-pipi` do Ninja Gaiden/Pipistrello (GPL3, NextOS/Muse) em `src/zn-nx`.
  Os catálogos de shader começam vazios. O Python com `zbic` fica em `~/sw/venv-dm/bin/python` no WSL.
- Como reproduzir: `scripts/A-guest.sh` (WSL) → `python3 -I src/zn-nx/build-local.py` (WSL) → `scripts/deploy.sh all` → `scripts/run.sh <tag> 1 <s>`.
  O `run.sh` roda desacoplado do SSH. O `run-test.sh` põe o volume em 0 durante o teste, restaura volume e clocks e religa o ES.
- Aparelho: R36S-V12 Panel 4, <ip-do-console>, dArkOS trixie (glibc 2.41), 895 MB de RAM e zram de 512 MB. Instalado em `/roms/ports/zenonia/` (binário `e1df3459…`, RomFS `beea4f8d…` conferido no console).

## Manhã 23/12: b69…b80, jogo alcançado, mapa preto (PAUSADO pelo usuário)
- b70: vertex escrevia `v_attr9` → tradutor declara as varyings escritas além de 0–7 (tag `var9`). b72: 0 placeholders.
- **b72–b74: jogo alcançado** (HUD, nível 1, guia de controles; Ayles Village com diálogo). O guia fecha (provável: rolar até o
  fim + botão). START só chega com `SDL_GAMECONTROLLERCONFIG` do GO-Super (`/opt/inttools/gamecontrollerdb.txt`; run-test.sh).
- b75: **save rápido gravado** (`saves/slot_000_*`). Daí em diante: título → só A (cursor já em Load Game) → Regret's House (~5 min).
  Não apertar "baixo" no menu (b76 caiu em Settings; SettingData não mudou).
- **Mapa preto (aberto):** o mundo é desenhado na RT 1280x720 (par 17/23, ~60 sprites ASTC) e composto na janela pelo par 22/33.
  Mapa de luz 640x360 = branco (ok); UBOs do vertex (cor 1, flip 1, matriz, projeção) e do fragment (fcb3_0=0,1,1,0; modo 0) sãos.
  Sonda de 5 pontos da RT do mundo: quase preta (centro 5a0401). Fica na tela "Regret's House" + caixa de dica (a dica muda, o relógio anda).
  Hipóteses: camada de fade preta que não some, ou sprites do mundo sem cor. b80 (rodando ao pausar) despeja a RT inteira:
  `reports/rt-f*-id*-1280x720.ppm` no console (`ZN_PROBE_DUMP`).
- Tradutor: F2I/I2F 0x4cb e F2F/SEL 0x4ca com operando **cbuf** liam rb (tag `f2icb`); corrigido, sem efeito visível no mapa.
- Diagnósticos novos: `ZN_TEX_SAMPLED`, `ZN_TEX_PROBE` (pixels via FBO em 0x25/0x9a), `ZN_PROBE_DUMP=<dir>`, `ZN_UBO_PAIR=a/b`
  (no rastreio `T2_DRAW_TEXTURE_EVERY`), memprof com `gpu_memory`/mem_profile do kbase.
- Comando base: `RUN_ENV="ZN_NPAD_HANDHELD_ONLY=1 T2_TEXTURE_BUDGET_MIB=640 ZN_TEX_EVICT_MIB=96 ZN_TEX_CACHE=/roms/ports/zenonia/texcache.bin"`
  `bash scripts/cycle.sh <tag> 1 420 "200:b 214:b 228:b 242:b 256:b 270:b"` (apagar `texcache.bin` antes).

## Madrugada 23/12 (2): b61…b68, abertura da história e despejo de atlas
- b61: `DrawElementsInstanced` resolvido → **diálogo de abertura** (texto ok). Retrato magenta = LDC decodificado com o layout do
  operando cbuf (banco 24): LDC usa offset s16 em 20..35 e banco em 36..40 (`translator.py`, tag `ldc`). O erro abortava o
  gen_catalog inteiro (nenhum shader novo entrava). b62: retratos ok.
- Memória: na cena, 66% de iowait. VmRSS ~470 MB é quase todo GPU (kbase `gpu_memory` 107290 páginas = 419 MB em b67);
  146 atlas ASTC 2048² (294 MB) + R8. Só ~28 MB são amostrados por 300 quadros; 357 MB nunca (contador `ZN_TEX_SAMPLED`).
- **Despejo** (`nvn_textures.h`, tags `evict`/`evdel`): blocos ASTC lineares vão para `ZN_TEX_CACHE` (arquivo no cartão,
  ~300 MB, recriado a cada sessão); a cada 30 quadros, se residente > `ZN_TEX_EVICT_MIB` (96), atlas sem amostragem
  há 240 (depois 30) quadros são **apagados e recriados com 1 bloco** (trocar só o armazenamento não devolve memória no
  Mali: b66). No bind, volta do arquivo (~35–40 ms). b68: GPU 419→295 MB, iowait 21%→2,5%, retratos restaurados ok.
- b68 parou em `ZERO_SHADER_NOT_PINNED` (rodada sem coleta) → b69 com coleta.
- R (SKIP) segurado não pulou a cena; injetor atrasa sob thrash.

## Madrugada 23/12: b24…b61, até o menu com texto e a escolha de classe
Por captura (`runs/b54`, `b55`): **título com texto ("Press A", versão, copyright), menu New Game/Load Game/Settings/Guide e seleção de classe ("Paladin")**.
O áudio gera amostras (`AUDOUT_HOST_PROFILE nonzero-total>0`, com volume 0 no teste: ninguém ouviu ainda).
Correções, uma por rodada (backup `*.before-<tag>`):
12. `BindStorageBuffer(s)` vira no-op (`unknoop`). Catálogo traduzido (shaders do Unity 6: 11 vértices + 19 fragmentos).
13. `DrawArraysInstanced` (402) e `DrawElementsInstanced` (403) → DrawArrays/DrawElementsBaseVertex; registra se vier instâncias≠1 (`dai`, `dei`).
14. Tradutor: **BFI imediato** (`0x36f` com b51=0) por máscara (o GLES 3.0 não tem `bitfieldInsert`); `gen_catalog` mapeia os bancos c[3..17] → binding n-3 (o Zenonia usa c[5]).
15. Orçamento de textura conta o tamanho real: ASTC comprimido, R8 com 1 byte (`budget`).
16. **R8 nativo** (`r8`, `ZN_R8_NATIVE`, padrão 1): as 60 texturas R8 de 2048² da carga eram RGBA8 (16 MiB cada) e viram GL_R8 (4 MiB) com swizzle de GL.
    Com `ZERO_ZX_GAME` o decodificador põe o R no canal 0 (o swizzle NVN vai no bind). Pegar o canal errado deixava **todo o texto invisível**.
17. `FlushMappedRange` passando do fim do pool → corta no fim (`clamp`).
18. **Stubs de TLS**: o padding dos segmentos não comportava nenhum stub (`sites=0`, 10 milhões de traps na carga). Região própria em 0x7e00000 (abaixo do rtld, ao alcance de B): 519 stubs (`tls_stubs.h`, `region`, `ZN_TLS_STUB_REGION`).
19. TransferMemory de 64 MiB do nvdrv ficava em dobro: a fonte é devolvida com `madvise` e a cópia é esparsa (`tdrop`, `T2_TRANSFER_SPARSE_COPY=1`): −70 MiB.
20. **Texturas nos pools 0x24 em dobro** (183 MiB em 80 s): as páginas da textura no pool voltam ao sistema depois do envio ao GL; o refresh só reenvia se o jogo reescreveu páginas (mincore). Isso fez a carga terminar (`tdrop`, `ZN_TEX_POOL_DROP`).
21. WriteTexels em pool com cache (0x24) marca a textura suja (o atlas do TextMeshPro nunca recebia flush) (`dirty`).
22. Alvo de render nulo com view não nula: ignorado (`detview`).
- **Controle**: o jogo lê o Npad **Handheld (0x20)**. No R36S o botão A físico é `BTN_EAST` (no `inject.py` é `b`). `ZN_NPAD_HANDHELD_ONLY=1` deixa só o Handheld e o applet devolve 0x20 (com No1+Handheld ligados, cada A reabria o applet de controles).
- **Memória**: zram extra de 768 MB por sessão (hot_add, zram0 do firmware intacta) + swappiness 100/page-cluster 0, tudo desfeito no fim (`run-test.sh`, `ZN_ZRAM_MB`). Sem isso, OOM ao carregar o mundo (b55).
  O mundo carrega 123 ASTC 6x6 de 2048² (cerca de 1,9 MB cada). Com o orçamento de 384 MiB, parou em `T2_TEXTURE_BUDGET`; b60/b61 rodam com 640.
- `ZERO_RENDER_SCALE=4` (janela 1920x1080 → 640x360) foi tentado. Admite BGRA8 (0x9a), mas para em `NVN_LC2_SCALED_STORAGE_ALIAS`. Fica para depois (ganho de GPU e de memória).
- Desempenho: boot até o título em cerca de 3 min (CPU a 1008–1296 MHz por calor, 80 °C). Título a cerca de 18–20 q/s.
- Ferramentas novas: perfil de memória no `run-test.sh` (`MEMPROF_AT`, `memcat.py`, `poolmem.py`, `top -H`, `PMP_N` com pilhas por gdb), `scripts/png.sh`, `T2_DRAW_TEXTURE_EVERY` + `ZN_UBO` (uniforms do desenho), `ZN_DUMP_R8`.

## Noite 22→23/12 (autônomo, usuário liberou o R36S): b2…b23
Paradas vencidas, uma por rodada (cada correção com backup `*.before-<tag>` em `src/zn-nx/native-pipi/`):
1. `pthread_mutex_lock` aborta na inicialização estática: o SDK 22 lê o handle da thread em **TLS+0x110**. O host grava esse valor (`threading.h`, `loader.c`, tag `tls110`).
2. bsd `RegisterClient` com config versão 0xc: aceita ≤12 (`bsd.h`, `v12`).
3. `IApplicationFunctions` cmd 210 (novo, sai em `AttachReadableHandleToSystemEvent`): agora devolve um evento que nunca dispara (`ipc.h`, `af210`).
4. `nvnBufferGetAddress` numa **cópia** do NVNbuffer de 48 bytes (Unity 6 copia o struct). Passa a ser identificada pelo valor {device, pool, offset, size} (`nvn_memory.h`, `copy`).
5. `Save/RestoreZCullData` com 4 KiB: ignorado, porque é metadado Tegra (`nvn_commands.h`, `nvn_render.h`, `zcull`).
6. Textura ASTC 6x6 sRGB (0x8b): ASTC passa a valer para os 14 tamanhos de bloco, com layout por bloco (`zero_bc*.h`, `nvn_textures.h`, `nvn_replay.h`, `zero_texture_writes.h`, `astcN`).
7. Thread de entrada girando em `GetTouchScreenStates`: no SDK 22, a palavra 0 de cada slot do LIFO do HID é um **seqlock** (ímpar = escrevendo). Gravamos 2n-1, os dados, depois 2n (`input_ring.h`, `seqlock`). Achado com `ZN_CENSUS_AFTER` + `MOMO_STACK_SAMPLE_*`.
8. `GetNpadJoyHoldType` → 0x58cca: a seção nova **NpadCondition em shared+0x3E200** ganha tipo em +8 e flag 1 em +12 (`input.h`, `npadcond`).
9. Applet de controles: `ILibraryAppletCreator` cmd 3 (16 bytes), acessor cmds 170/90 e args versão 9 (`zero_controller_applet.h`, `cmd3`). Completa com o controle físico.
10. Formato 0x33 (DEPTH24) tratado como D24S8 (`nvn_textures.h`, `d24`).
11. `GL_INVALID_ENUM`: RGBA16F com `GL_HALF_FLOAT_OES`. A Mali-G31 exige `GL_HALF_FLOAT`; um invólucro em `nvn_bridge.h` (`halffloat`) resolve.
- **b23**: primeiros `nvnQueuePresentTexture`, capturas 640x480 **pretas** (shaders ainda são marcadores: catálogo vazio), 26 shaders coletados.
  Sai em `NG_NVN_UNKNOWN_CALLED nvnCommandBufferBindStorageBuffer`. RSS de 760 MB, MemAvailable mínimo de 62 MB.
- Ferramentas novas: `scripts/tools/{symb,gotname,strref}.py` (símbolo mais próximo, nome da GOT, strings usadas por uma função) e `ZN_CENSUS_AFTER=<s>` no host (censo das threads sem parar o jogo).

## Primeiro resultado (b1, 22/12)
- O runtime carrega os 4 módulos e passa pelos serviços sm, pctl e time. Ele **para em `GUEST_SVC_BREAK`** (`sdk.text+0x182ed0`), logo depois que o `time:u` cmd 20
  (GetSharedMemoryNativeHandle) entrega a memória compartilhada e o `MapSharedMemory` a mapeia. O aborto vem da inicialização estática (`rtld → sdk`).
  RSS de 94 MB. Log: `runs/b1/test-b1.log`.
- Hipótese: o SDK 22 lê o relógio pela memória compartilhada do time com um layout diferente do que `native-pipi/clocks.h` preenche (feito para o SDK 19).

## Regra de teste
- **O R36S é o aparelho de jogo do usuário.** O b1 fechou o CrossCode que ele jogava. Antes de cada sessão de testes, perguntar se o console está livre (22/12: liberado para o Zenonia).

## Validação
- Local: extração, hashes e build feitos. No aparelho: título, menu e seleção de classe com imagem e texto (capturas). Controle por injeção (A = BTN_EAST). Som: amostras não nulas, ainda não ouvido. Mundo do jogo: carga em teste. Saves: não testado.
