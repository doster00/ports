# Estado do projeto

- Atualizado em: 2026-12-09 (RG43H chega ao título)
- Objetivo: Minishoot' Adventures (Switch) jogável no **R36S** pela rota NVN→Vulkan (DroidPlay), **sem pmunity** (pedido do usuário).
  O port do APK (`D:/Projetos/ports/minishoot`) está parado no login do Google Play Games.
- Dados: `<pasta-do-jogo>` (base `010039F01FF3A000` v0 + update v393216 = **1.0.6**).
  `scripts/extract.sh go` (WSL): NSZ→NSP (SHA-256 dos NCAs ok contra o cnmt) → `nx_extract` com as chaves do console do usuário →
  `gamedata/v393216/{ExeFS,RomFS}` (ExeFS 50 MB, RomFS 224 MB; dados do jogo, nunca distribuir).
- Engine: **Unity 2022.3.56f1 IL2CPP**, NVN. `main` build-id 063ba77a… (imagem 88 MB, bss 3,3 MB), `subsdk0` = multimedia,
  `sdk` SDK 19. Addressables: 69 bundles LZ4HC em `StreamingAssets/aa/Switch`, 176 MB → **750 MB descomprimidos**.
- Aparelho: R36S `dArkOSen-r36` (<ip-do-console>, 895 MB, zram0 512 MB lzo), Mali-G31 Vulkan 1.0.108.

## Montagem (scripts WSL em `scripts/wsl/`)
1. `prepare-nvn.sh`: perfil `profiles/010039F01FF3A000/game.tsv` (profile_guess) + `patch_nso` (main/subsdk0/sdk, sem erro).
2. `shaders.sh`: shader_split + spv_build (DroidPlay `f9c4792d`) → **3.253 shaders, 0 falhas**, 80 MB em `build/nvn/spv` (derivado do jogo).
3. `build-nvn.sh`: cópia do host do Chained Echoes + `src/dmpatch/ms-patches.py` → `build/bin/ms-nvn` SHA-256 **a391adb3**… (0 falhas, 0 indefinidos).
4. `scripts/stage.py` envia (tar por SSH) para `/roms/ports/minishoot-nx/{bin,nvn/patched,romfs,spv}`; teste: `r36s-boot.sh <s>`
   (para/religa o ES; `SHOTS`, `SMAPS`, `ZX`/`ZALG` = zram extra só na sessão; `DM_EXTRA`).

## Resultados no R36S (09/12/2026; logs em `experiments/2026-12-09-*`)
| Teste | Resultado |
|---|---|
| boot1 (host 5c6fade5) | SIGSEGV na libmali ao montar pipeline aos ~7 s: pixel shaders com `OpGroupNonUniformShuffle` (68 de 4.858, URP/TMP/UI) e o host supunha subgrupo em todos os estágios (Vulkan 1.0 não informa) |
| boot2 (a391adb3 + `DM_VK_SG_STAGES=0`) | **sem queda**; o `spv_limits` do DroidPlay reescreve (quad + derivadas finas). **Imagem correta por captura** (tela de carga, `experiments/2026-12-09-r36s-boot2/shot40.png`). OOM aos ~70 s |
| zram +1280 MB lzo | OOM aos ~78 s, pegada ~1,26 GB |
| `level0` com `preloadScenes=0` | igual: a queda é antes, em `InitializeGlobalObjects` (barra em 5%) |
| `DM_CE_TEXSTAT=1` | só 10 texturas ≥1 MB, ~62 MB: **não são texturas** |
| `SMAPS` | tudo `[anon]` (heap do Unity): 400 MB aos 55 s → 825 MB aos 65 s |
| zram +1792 MB deflate (4,6:1) | vivo até ~122 s, pegada **1,57 GB** (605 RSS + 960 swap) e subindo ~20 MB/s → OOM |

- Fluxo do jogo (Il2CppDumper em `build/il2cpp`, `GameManager.<InitializeGame>d__61.MoveNext` 0x19902E0): `InitializeGlobalObjects`
  (cena Addressables `-GlobalObjects`) → se `preloadScenes` (campo +0x22), `LoadScenes(baseScenesToLoad)` = pré-carga do mundo → `ActivateScenes`.
- **Veredito R36S: muro de memória.** Só os objetos globais passam de 1,6 GB de heap antes do título (o APK também estava a ~1,15 GB no
  título). Zram não resolve; cortar memória exigiria mexer no conteúdo das cenas do jogo (incerto, semanas).
- Validado: extração, shaders, host, boot até `nnMain`, Unity rodando, imagem da tela de carga. **Não** validado: título, gameplay, som, controle, saves.

## Arquivos alterados e reversão
- Cartão: `/roms/ports/minishoot-nx/romfs/Data/level0` = versão `preloadScenes=0` (SHA-256 3d81c9d1…); original em `level0.orig` (cca77e91…).
  Gerador: `src/tools/nopreload.py`. Reverter: `cp level0.orig level0`.
- Ferramentas: `src/tools/sf_list.py` (objetos de arquivo serializado Unity 22 sem type tree), `annot.py` (desmontagem anotada com script.json).
- Console após os testes: ES ativo, só zram0 (512 MB), nenhum processo do jogo.

- Observação do usuário (09/12): no PC o jogo passa de 2 GB e parece carregar o mundo inteiro na memória. Confirma que o design é
  "mundo todo residente" (texto da própria tela de carga: "preload Minishoot' World… seamless exploration").

- Conteúdo dos bundles (`src/tools/bundle_nodes.py`, `scene_classes.py`): 459 MB serializados + 233 MB `.resS` (texturas/malhas)
  + 58 MB áudio. As 15 cenas (bundle `36c967…`, 320 MB) têm **622 mil objetos**: 177 mil GameObjects, **20.367 ParticleSystem (154 MB
  serializados)**, 6.530 Tilemap (79 MB), 80 mil SpriteRenderer, 90 mil MonoBehaviour. A maior cena: 203 mil objetos.
  Reduzir texturas corta no máximo ~100–200 MB; não resolve o R36S.

## RG43H (09/12/2026, `experiments/2026-12-09-rg43h-boot1`)
- dArkOS RG43H em <ip-do-console> (1.968 MB, zram0 1,5 GB + swap 256 MB no cartão do firmware, sem zram extra). Mesma pasta e host a391adb3
  enviados por `stage.py` (`R36S_HOST=<ip-do-console>`; `MSYS_NO_PATHCONV=1` no Git Bash para `get`). `level0` **original** (com pré-carga).
- `r36s-boot.sh 180` com `DM_VK_SG_STAGES=0`: **sem queda, carga termina e chega ao título** (PLAY/OPTIONS, imagem certa por captura
  `s1441.jpg`/`s2671.jpg`, ~145 s e ~170 s). Pico aos 40 s (RSS 1,72 GB, disponível 68 MB); estável depois em **RSS ~1,1 GB + 1,4 GB na zram**
  (zram 1,4 GB → 360 MB comprimidos), disponível ~260 MB. Temperatura 64–75 °C.
- Desempenho no título: frame ~40 ms (≈25 fps), GPU 40 ms/frame, 34 draws; render **1920x1080** (perfil docked?) na tela 1024x768.
- Teste por SSH com o ES parado; não validado: entrar no jogo (PLAY), gameplay, som, controle, saves, proporção 4:3.

## RG43H: resolução reduzida (09/12/2026, `experiments/2026-12-09-rg43h-dock540{,b}`)
- **O down res só vale em MODO DOCK** (`DM_OPMODE=1`, sempre). O Unity (main 1.0.6, função `0x9d3300`) chama `GetOperationMode` e, se 1,
  devolve 1920x1080 fixo. O jogo **não importa** `oe::GetDefaultDisplayResolution`: `DM_DISPLAY_W/H` do host não muda nada (medido: swap
  chain e passes seguiram 1920x1080).
- Correção: `scripts/gen-res-patches.py <ExeFS/main> <main.text.bin> profiles/010039F01FF3A000/patches.py [W H]` (padrão 960x540) troca os
  4 MOVZ do ramo dock (`0x9d3388/8c`, `0x9d33a0/a8`) com bytes originais conferidos; depois `scripts/wsl/prepare-nvn.sh main` e enviar
  `build/nvn/patched/main.*`. Host continua a391adb3. `main.patched.bin` novo **cbb0b4f8** (antes 002600da).
- Resultado (`DM_VK_SG_STAGES=0 DM_OPMODE=1`): `WindowCrop 960x540`, título com interface inteira e certa (captura `dock540/shot_781.png`);
  **título a 60 fps** (frame p50 16,6 ms, GPU 16,6 ms; antes 40 ms ≈ 25 fps).
- Problema à parte (já existia no 1080p): aos ~135 s parado no título o jogo cria uma textura **8192x8192 RGBA8 de 262 MB**, a memória cai
  a ~50 MB livres e os quadros quase param (6 em 40 s). Na 1.ª execução houve ainda `VK_ERROR_SURFACE_LOST_KHR` aos 43 s (100 ms por quadro);
  não se repetiu na 2.ª.
- Reversão: no cartão `nvn/patched/main.patched.bin.orig-res` (002600da); no PC `build/nvn/patched.before-res/`; apagar
  `profiles/010039F01FF3A000/patches.py` e refazer `prepare-nvn.sh main`.

## Próximo
- RG43H: descobrir o que cria a textura 8192² (atlas? render target? `ser=`/pass no run.log) e se dá para reduzir; entrar no jogo
  (PLAY) e medir memória/fps em jogo; depois som e controle. usuário: confirmar a imagem em 960x540 na tela.
- R36S: só com corte de conteúdo do `-GlobalObjects` (medir antes o que a cena carrega).

## Arch-R 3.2.0 no RG43H (14/12/2026, <ip-do-console>)
- Pasta `/roms/ports/minishoot-nx` (host a391adb3, main 960x540 cbb0b4f8). Teste por SSH com `scripts`-equivalente `ms-archr.sh`
  (para `sway.service`+`archr-launcher-session.service`, roda `DM_VK_SG_STAGES=0 DM_OPMODE=1 DM_AUDIO=0`, religa no fim).
- `VK_KHR_display` funciona sem o sway (1024x768 60 Hz, swapchain 3 imagens, WindowCrop 960x540), mas o jogo cai em ~3 s:
  `CRASH sig=11 addr=0xfffffffffffffff1 pc=sdk+0xc8e154 lr=sdk+0x13ec10`, thread principal, logo após montar o save. Igual com
  `DM_ALIAS_SIZE=0x118000000` (reserva cai de 64 GB para 8 GB, mas segue em 0xfffd…).
- Hipótese principal (não provada): o kernel do Arch-R usa VA de 48 bits e tudo (guest AS, heap do host, pilhas) fica acima de 2^39;
  o dArkOS do RG43H tem VA de 39 bits (`entries/wine-on-darkos.md`) e lá o mesmo binário chega ao título. Teste que separa: calço
  LD_PRELOAD que dá endereços < 2^39 aos `mmap` sem endereço (host + libmali) e repetir.

## RG43H: lançador do menu (15/12/2026)
- `port/Minishoot NX.sh` (sha 5bdbfa63) instalado em `/roms/ports/Minishoot NX.sh` no RG43H dArkOS (<ip-do-console>). Fecha o ES por
  `systemd-run` (`entries/launcher-closes-es.md`; `keepes` na pasta desliga) e o religa ao sair; host a391adb3, main 960x540 cbb0b4f8,
  `DM_VK_SG_STAGES=0 DM_OPMODE=1 DM_AUDIO=1`, `perfoc on`, saves em `minishoot-nx/saves`, log em `minishoot-nx/log.txt`.
- Teste como se aberto pelo ES (75 s, por SSH): ES inativo durante o jogo, controle `/dev/input/event4`, áudio ALSA 48 kHz sem underruns;
  disponível 49 MB aos 75 s; `systemctl stop minishoot-nx-port` → saída limpa e ES de volta. Imagem não conferida nesse teste.
- Pendente (usuário): imagem 960x540 na tela, PLAY/gameplay, som, controle, saves, Select+Start. Risco conhecido: textura 8192² aos ~135 s no título.
- **1.º teste do usuário pelo menu (15/12, 13:52):** chegou ao título (WindowCrop 960x540 ok), New Game → escolha de dificuldade → **OOM-kill
  aos ~225 s** (PORT_EXIT=137; dmesg: anon-rss 445 MB + **file-rss 1,0 GB** = memória da GPU no Mali). Textura 8192² de 262 MB criada aos ~40 s
  (ser=752). Fps no front 4–6/s durante a carga. Som 48 kHz com 3 underruns. Log copiado em `experiments/2026-12-15-menu-newgame-oom.log`.
- Próximo: cortar memória de GPU antes da cena do jogo — testar opções do host já existentes, uma por vez: `DM_TEX_HALF_MIN`/`DM_TEX_SHIFT`
  (texturas pela metade), `DM_VK_IMAGE_BUDGET_MB` + `DM_VK_IMAGE_EVICT`, e descobrir o dono da 8192² (atlas?) para reduzir só ela.

## RG43H: memória da GPU no New Game (15/12/2026 tarde, `experiments/2026-12-15-rg43h-texmem`)
- Script `scripts/ms-oom.sh` (no console `~/ms-test`): mesmo ambiente do lançador (sem ES, `DM_OPMODE=1`, main 960x540 cbb0b4f8,
  `WindowCrop 960x540`), A injetado de 5 em 5 s a partir de 120 s; a cada 5 s mede RSS, swap, GPU (`mali0/gpu_memory`) e zram; capturas com `SHOTS`.
  Captura aos 150 s = cena de abertura do New Game (`t2-150s.png`), ou seja, a injeção chega ao mesmo ponto do usuário.
- **Dono da 8192²**: atlas de sprites `MapDeco` (`sactx-0-8192x8192-Crunch-MapDeco-b844f53e` + gêmeo `_NormalMap`, bundle
  `eec0219a7a9759b0feb4593ed1231947`), DXT5 Crunch com 1 nível; o host converte BC3→RGBA8 (conv=3, vk 37) = 262 MB (seriam 64 MB em BC3/ASTC).
  É textura "limpa": o despejo por idade a descarta (~80 s) e o jogo a recria (~115 s). `DM_NVN_TEXINFO=1` não imprime nada neste host.
- Medidas (sem som):

| Teste | GPU 40 s | GPU pico | Resultado |
|---|---|---|---|
| referência | 751 MB | 983 MB | vivo até 280 s, disponível ~43 MB e zram cheia |
| `DM_TEX_HALF_MIN=67108864 DM_TEX_SHIFT=1` | 333 MB | 784 MB | vivo até 280 s, disponível 87–102 MB; `texhalf ser=727 8192→4096` |
| idem, repetição de 360 s | 333 MB | 847 MB | **OOM ~185 s** (anon 478 MB + file-rss 953 MB): a sobrevida anterior foi sorte |
| `DM_VK_IMAGE_BUDGET_MB=256 DM_VK_IMAGE_EVICT=1` | 760 MB | 971 MB | **OOM ~190 s**; o host não consegue despejar (438 MB acima do orçamento, 0 MB liberáveis: pool por ID / escritas pela GPU) → descartado |
- **Conclusão:** na queda o host tem só **282 MB em imagens** (`image memory`), mas a GPU tem ~850–950 MB: **mais de 550 MB da GPU não são
  texturas** (buffers/pools do guest importados no Vulkan, staging?). A metade da 8192² ajuda (−200 MB na carga), mas não basta;
  o orçamento de imagens não age. Zram (1,5 GB) também enche.
- Próximo: quebrar a memória da GPU por objeto com `vkmemlog` (`LD_LIBRARY_PATH`, `entries/droidplay-gpu-memory-measure.md`) em
  buffers × imagens × pools; depois atacar o maior. Manter `DM_TEX_HALF_MIN=67108864` como candidato para o `port.env`.
  Redução real do `MapDeco` no bundle (gerador sobre a cópia do usuário, como o `nopreload.py`) só se a GPU ainda precisar desses 200 MB.

## RG43H: quem ocupa a GPU, e a correção (15/12/2026 fim de tarde, `experiments/2026-12-15-rg43h-vkmemlog`)
- `tools/gpu/vkmemlog` v2 (classifica cada `vkAllocateMemory` pelo bind; resumo a cada 10 s; chamador por `dladdr`), via
  `LD_LIBRARY_PATH=~/ms-test/vkml` no `ms-oom.sh`. Chamadores no host a391adb3 (addr2line em `build/bin/ms-nvn`):
  `ar_alloc` (arena, 8×16 MB = 128 MB, **nunca liberada**), `stg_new` (pool de staging 8×16 MB = 128 MB, aparado só após 4096 chunks),
  `gc_alloc` (geocache 32 MB), `img_mem` (imagens).
- **A conclusão anterior ("550 MB não são imagens") estava errada**: o `image memory` do host conta menos. Medido no New Game
  (`stgpool0.*`): aos 190 s Vulkan vivo 817 MB = **imagens 540 MB** (~23 atlas novos **2048×2048 RGBA8 = 16 MB cada**, BC convertido)
  + buffers 258 MB; GPU 805 MB → OOM. Driver fora do Vulkan: só ~40 MB.
- Correção sem recompilar: `DM_TEX_HALF_MIN=4194304 DM_TEX_SHIFT=1` (2048² e maiores pela metade) + `DM_VK_STG_POOL=0`:
  **300 s vivo dentro da fase**, GPU no pico 544 MB (pós-carga 350–500), imagem certa nas capturas `half2k-shot_2671/4441.png`. Um só teste, sem som.
- **Calor:** o `ms-oom.sh` e o lançador ligavam `perfoc` (GPU 1 GHz, limites térmicos 83/93 °C) e **nunca desligavam**: o console
  ficava no ES com CPU 2 GHz fixa → 88 °C. Agora: perfoc só com `PERFOC=1`; na saída `perfoc off` + `perfnorm` (trap + `ExecStopPost`).
  Sem perfoc, no título: 82 °C, GPU 700–800 MHz, quadro p50 17 ms (~57–60 fps). **Fps na fase sem perfoc ainda não medido**
  (o teste `noperfoc.*` ficou no título: injeção de A perdida).
- Lançador `port/Minishoot NX.sh` **06556fef** instalado (antes 5bdbfa63, cópia `minishoot-nx/Minishoot NX.sh.before-texhalf`);
  `scripts/ms-oom.sh` e73d800c (antes `.before-perfnorm`).
- Próximo: medir a fase sem perfoc (fps + temperatura) começando com o console frio; se faltar desempenho, PERFOC=1 só com os
  limites térmicos originais. Memória restante: arena de 128 MB que nunca é liberada (mudança no host). usuário: jogar pelo menu e
  confirmar som/controle/imagem, e se a temperatura está aceitável.
- **Tetos de clock (15/12, `cap.*`)**: lançador d789d6b4 e `ms-oom.sh` 7341fd26 aceitam `CPU_MAX` (kHz) e `GPU_MAX` (Hz) e restauram
  2016000/900 MHz na saída (trap + `ExecStopPost`). Sem teto por padrão. Título com `CPU_MAX=1608000 GPU_MAX=700000000`: **71 °C** (sem teto
  82 °C, com perfoc 88 °C), quadro p50 19,5 ms / p95 36 ms (~51 fps; sem teto 17 ms). Fase não medida: em `noperfoc` e `cap` as injeções
  de A (120–290 s, event4 certo) não saíram do título, ao contrário de `half2k` (única diferença: vkmemlog no LD_LIBRARY_PATH) — investigar.
- **Injeção corrigida (15/12 noite):** o front mapeia BTN_SOUTH ("a" do inject.py) para o **B** do Switch; o A é BTN_EAST ("b").
  `ms-oom.sh` usa ":b" por padrão (era o motivo de ficar no título). Também aceita `HOSTBIN`.
- **Referência na fase (`ref2.*`, host a391adb3, tetos CPU 1,6 GHz/GPU 700 MHz):** 30 fps estáveis (quadro 33 ms), 74 °C aos 6 min,
  livre 150–170 MB, GPU pico 541 MB, buffers 160 MB (arena 128 = 8 chunks × 1 bloco de 16 MB + geocache 32).
- **Arena (host 83356e33, `src/host-patches/arena-idle-trim.diff`, originais `.before-arenatrim` no droidplay-core do WSL):**
  `DM_VK_ARENA_BLOCK_KB` (tamanho mínimo do bloco) + `DM_VK_ARENA_IDLE` (libera blocos ociosos do fim). Com 4096/300 (`arena4m.*`):
  buffers 160 → **64 MB**, GPU pico 541 → 441 MB, na fase 402 → 306 MB, livre no fim 148 → 197 MB, 30 fps, imagem certa. Só IDLE com
  blocos de 16 MB (`arena.*`, host dbe70b84) não muda nada.
- Texturas a partir de 1024² (`half1k.*`): só −20 MB de imagens → descartado, fica 2048².
- **Instalado:** `bin/ms-nvn` = 83356e33 (original `bin/ms-nvn.a391adb3`), lançador **295200a0** com DM_VK_ARENA_* e tetos por padrão
  (`CPU_MAX=0`/`GPU_MAX=0` no port.env tiram). Conferido abrindo pelo lançador: tetos aplicados, ES fechado, ao sair 2016000/900 MHz/ondemand e ES ativo.
- Falta: usuário jogar (som, controle, saves, calor no uso longo); RAM em outras áreas do mapa (o teste fica parado na 1.ª sala).

## Renomeado (15/12/2026 noite)
- Pasta `D:/Projetos/ports/minishoot-nx` → `minishootadventure`; no RG43H `/roms/ports/minishoot-nx` → `/roms/ports/minishootadventure`,
  lançador "Minishoot NX.sh" → **"Minishoot Adventures.sh"** (9364d665, unidade `minishootadventure-port`); scripts atualizados.
  Port APK do RG43H (`/roms/ports/minishootadventures` + "Minishoot Adventures.sh" antigo, 562 MB) **apagado** a pedido do usuário.
  Seções acima falam de caminhos antigos. Teste do lançador novo: tetos aplicados, ES volta, clocks restaurados. usuário vai testar.
