# Chained Echoes — estado

## 06/12/2026 — análise (não iniciado)

- Fonte: GOG Windows 1.41 (88790) + DLC Ashes of Elrant, instaladores em `<Downloads>/Chained_Echoes_1.41_(88790)_win_gog`.
  Extraídos com innoextract em `gamedata/gog` (1 GB; dados do jogo, nunca distribuir).
- Engine: **Unity 2020.3.36f1 IL2CPP** (`GameAssembly.dll` + `il2cpp_data/Metadata/global-metadata.dat`, sem `Managed/`).
  Não é Mono, ao contrário do que se supunha. Plugins: Galaxy, Steam, Xbox GDK, Rewired.
- Veredito: **sem rota pelo PC** (pmunity não converte IL2CPP de Windows; mesmo caso de Blasphemous 2/Pipistrello).
- Rotas possíveis, todas dependem de arquivo que não temos:
  1. **Switch** (pedido original): falta o NSP/XCI/NSZ. Unity no Switch usa NVN → rota NVN (DroidPlay/NVN→GLES), cara e incerta (Animal Well ~20 fps).
  2. Build Linux/macOS/Android Mono do mesmo jogo, se existir — não encontrado.
- Console alvo: RG43H.
- Próximo passo: o usuário traz o dump de Switch; então `tools/switch/swpkg.py` → ver `subsdk*` (opengl vs nvn) antes de qualquer promessa.

## 06/12/2026 — dump de Switch chegou (triagem feita)

- Entrada: `<Downloads>/Chained Echoes [NSZ]` (base v0 + atualização v1310720 = 1.41; DLC NSP e tradução russa não usados).
  `scripts/wsl/preparar-switch.sh` (cópia do Crypt Custodian): NSZ→NSP com SHA-256 ok contra o cnmt, `nx_extract` com as chaves do console do usuário
  → `gamedata/switch/{ExeFS,romfs}` (ExeFS 44 MB, RomFS 905 MB; dados do jogo, nunca distribuir).
- ExeFS: `main` build-id 17b6a110cc529fbe702b09f1ba1da61d = SwitchPlayer Unity **2020.3.36f1 IL2CPP** (78,8 MB de imagem, bss 3,4 MB);
  `sdk`; `subsdk0` = `multimedia` (vídeo, não gráfico). Sem `opengl`: o `main` chama **NVN** (nvnWindow*, nvnProgram*…).
- RomFS: `Data/` Unity com Addressables — `StreamingAssets/aa` 815 MB em 637 bundles (shaders NVN dentro deles).
- Veredito: rota **NVN → Vulkan pelo host DroidPlay** (mesma do Absolum, que abriu no RG43H; Animal Well ~20 fps). Não é a rota curta
  OpenGL/NextOS. Custo estimado em semanas: host + perfil por jogo + extração/tradução dos shaders Unity 2020 dos bundles (o leitor do
  `shader_split.py` foi testado só em Unity 2018.3). RAM: imagem pequena; risco está nas texturas BC descomprimidas na CPU.
- Nada rodou no aparelho. Aguardando decisão do usuário para iniciar a rota NVN.

## 06/12/2026 — R36S: primeiro boot pelo DroidPlay (sem shaders)

- Alvo trocado para **R36S** a pedido do usuário (<IP do console>, `dArkOSen-r36`, 895 MB, zram 512 MB lzo; chave de host conferida).
- Perfil provisório `profiles/0100C510166F0000/game.tsv` (IDs de build medidos; memória pelo `profile_guess.py`: SDK 14, sys_resource 16 MB,
  bloco de 5 GB, pool 3,2 GB). DroidPlay `f9c4792d` + patches Linux do Animal Well; clone parcial ampliado (`scripts/wsl/dp-sparse.sh`).
  `lz4.block` mínimo em Python puro (`scripts/pyshim`) porque o WSL não tem pip; o `prepare-nvn.sh` usa o venv `~/sw/venv-dm`.
- `scripts/wsl/prepare-nvn.sh` (patch_nso: main/subsdk0/sdk; regra de alinhamento de regiões do SDK casou no `sdk`) e
  `scripts/wsl/build-nvn.sh` (do Absolum, sem o flip do FNA3D) → host `build/bin/ce-nvn` sha256 **bdc8bc2b**…, 0 falhas, 0 indefinidos.
- No cartão: `/roms/ports/chainedechoes/{bin,nvn/patched,romfs}` (romfs 909 MB; dados do jogo, nunca distribuir). Teste:
  `scripts/r36s-boot.sh <s>` (para/religa o ES, volume 0, mede RSS/swap a cada 5 s; `DM_EXTRA="VAR=x"`); zram temporária: `scripts/r36s-zram.sh <MB>`.
- **Medido** (logs em `experiments/2026-12-06-r36s-boot/`):
  - Boot completo até `nnMain`, RomFS montado, Unity entra no laço e apresenta quadros 1920x1080 pelo front DRM. Sem shaders traduzidos
    (14 chaves "no translated shader"), então não há imagem do jogo ainda. Sem pipelines Vulkan criados.
  - Aos ~60–80 s (carga da primeira cena) o guest mapeia ~1 GB e o processo é morto por OOM (anon ~350 MB + file ~300 MB + zram 512 MB cheia).
    `DM_OPMODE=0` e `DM_VK_IMAGE_BUDGET_MB=96` **não mudam nada** (memória é do heap do Unity, não das imagens do host).
  - Com zram **temporária de 1280 MB**: sobrevive 180 s; estabiliza em RSS 384 MB + swap 1,24 GB (pegada ~1,6 GB), 80 °C, ~5,8 apresentações/s
    sem desenhar. Zram restaurada para 512 MB depois; ES ativo.
- **Veredito parcial:** o código roda no R36S; o muro é memória (jogo pede ~1,6 GB tocados vs 895 MB). Depende de zram maior no launcher
  (mudança de sistema temporária, só durante o jogo) e de quanto desse volume é frio. Não medido: taxa de compressão da zram (`mm_stat`).
- Próximo: (1) medir `mm_stat` da zram no pico para saber a RAM real usada; (2) traduzir os shaders Unity dos bundles
  (`shader_split.py` sobre `romfs/Data` com `DM_GAME=0100C510166F0000`) → `DM_SPV_DIR`; (3) primeira imagem por captura do front DRM.

## 06/12/2026 (tarde) — R36S: mm_stat, shaders traduzidos, primeira tentativa de imagem

- **mm_stat (zram 1280 MB, sem shaders, 180 s)**: pico 1255 MB de páginas na zram ocupando **377 MB** (3,45:1); RSS 381 MB.
  RAM física real ≈ 760 MB de 895, zram 98% cheia. Log `experiments/2026-12-06-r36s-boot/rss-zram1280-mmstat.log`.
- **Shaders**: `scripts/wsl/shaders-ce.sh` (shader_split + spv_build, DroidPlay f9c4792d) → 3.870 shaders (1.900 PS, 1.896 VS, 73 CS),
  **0 falhas**, 9.636 módulos, 129 MB em `build/nvn/spv` (derivado do jogo, não distribuir); copiado para `/roms/ports/chainedechoes/spv`.
- **Com `DM_SPV_DIR`**: aos ~66 s cria 7 pipelines + 21 bibliotecas (1,15 s) e passa a desenhar a ~10 quadros/s (quadros de 75–490 ms);
  **morto por OOM aos ~90 s** (RSS 544 MB + zram 289 MB físicos, só 842 MB lógicos na zram) — com shaders a pegada física cresce e não cabe.
  Log `rss-spv-zram1280.log`/`run-spv-zram1280.log`.
- **Captura**: `ffmpeg -f kmsgrab` falha no kernel 4.4 do R36S ("Failed to get framebuffer"); `SHOTS=` do `r36s-boot.sh` não serve aqui.
  Imagem ainda não vista.
- Próximo: (1) captura por outro caminho (DroidPlay `DM_GPU_CAPTURE`/`DM_DUMP_DIR`, ou dump do swapchain no host); (2) memória: zram extra por
  sessão + `page-cluster=0`/`swappiness=100` (ver `port-knowledge/entries/adaptadores-nextos-licoes.md`), `MALLOC_ARENA_MAX=2`, e cortar
  o heap do Unity/texturas (render menor) — sem isso o R36S não passa da primeira cena.

## 06/12/2026 (noite) — R36S: zram por sessão, captura pelo host, muro de RAM física

- `scripts/r36s-boot.sh` reescrito (original em `.before-session`): `ZX=<MB>` cria **zram extra por sessão** (`zram-control/hot_add`, prioridade 10,
  removida no `trap EXIT`; zram0 do firmware intacta), `VMTUNE=1` (page-cluster 0, swappiness 100, min_free 16 MB, vfs_cache_pressure 50,
  restaurados), `MALLOC_ARENA_MAX=2`, `drop_caches` antes. `r36s-zram.sh` → `r36s-zram.sh.obsoleto`. No R36S: `mkswap/swapon` só por `/usr/sbin/…`; sem lz4 (lzo).
- **Captura**: `DM_GPU_CAPTURE` é só do backend Metal. No Vulkan: `DM_NVN_SHOT=<q1>,<q2>…:<caminho %d.png>` funciona (PNG 1280x720 da imagem
  apresentada). O gatilho `shot_now` ao lado de `DM_DUMP_DIR` **não disparou** (arquivo nunca consumido; não investigado).
- **ZX=1024 + VMTUNE + ARENA=2 + DM_SPV_DIR**: passou dos 90 s, morto por OOM aos ~110 s (zram1 1024 MB cheia, 3,1:1).
  Com `DM_VK_IMAGE_BUDGET_MB=96`: morto aos ~120 s; o orçamento não despeja nada (imagens 97→246 MB, "only 0 MB may go": escritas pela GPU / pool de texturas).
  No kill: **anon-rss 0,5 MB, file-rss ~400 MB** (mapeamentos do driver Mali) + ~320 MB comprimidos na zram; MemAvailable 8–25 MB desde 70 s.
  → o limite é RAM física (GPU + zram comprimida), não tamanho da zram. Logs `rss-zx1024-budget96.log`/`run-zx1024-budget96.log`.
- **Imagem**: `f110.png`/`f140.png` (≈75–80 s) **pretas** (todos os pixels 0). Os quadros têm ~23 draws, todos quads de tela cheia de uma cadeia
  de pós-processamento 1280x720→640→320→160 + passe 1920x1080: compatível com tela de carga em fade; nenhum sprite ainda. `[RED] no shaderDrawParameters`
  é só o teste de recurso 1.1 — o spv10 do Animal Well já declara a extensão (não é a causa).
- `DM_RENDER_SCALE` não serve aqui (só jogos com stub de quadro; Unity não tem).
- **Veredito:** no R36S (895 MB) o jogo não sai da primeira carga: precisa de ~400 MB de GPU + heap do Unity >1 GB. Cortar exigiria mexer no guest
  (qualidade de textura/mipmap do Unity, `QualitySettings.masterTextureLimit` via patch no IL2CPP) — trabalho grande e incerto. Recomendo voltar ao
  **RG43H (2 GB)** para ver a primeira imagem e só então decidir se vale reduzir memória para o R36S.

### 06/12 noite — o que ocupa a RAM (scripts/r36s-memprobe.sh, ZX=1024 + SPV; fotos em experiments/2026-12-06-r36s-boot/mem/)
- **GPU (Mali, fora de AnonPages/RSS):** 93.123 páginas = **364 MB** aos 85 s (`debugfs mali0/gpu_memory`). `mem_profile`: 385 MB, quase tudo em
  blocos grandes — 7×~17,8 MB (≈1920x1080 RGBA16F), 1×33,5 MB, 6×7,2 MB (≈1280x720 RGBA16F), 4×8,4 MB, 41×2,3 MB (texturas BC descomprimidas?).
  → alvos de render em 1920x1080 (o jogo desenha só 1280x720 dentro deles) + texturas expandidas.
- **Guest (anon do ce-nvn):** ~1,0 GB tocado (aos 100 s: 110 MB residentes + 886 MB na zram), ~3:1 → ~300 MB físicos. Heap do Unity/IL2CPP.
- Resto: slab 30 MB, cache de arquivos espremido a 30–40 MB, libLLVM 39 MB (compilador de shader do Mali) e libmali 21 MB no início.
- Conta aos 85 s: GPU 364 + anon 110–140 + zram ~280 + slab/cache/kernel ~100 ≈ 895 MB → sem folga.

### 06/12 noite — quem é a memória da GPU (medido)
- `DM_OPMODE=0` com desenho: **sem efeito** (GPU 358 MB; quadro ainda 1280x720 dentro de 1920x1080). A resolução não é o problema:
  alvos de render somam só ~25–55 MB (6 texturas 1920x1080 RGBA8, `DM_NVN_TEXINFO=1920x1080`).
- `src/vkmemlog/` = `libvulkan.so` intermediária (o host faz `dlopen("libvulkan.so")`, LD_PRELOAD não pega; usar `LD_LIBRARY_PATH=~/ce-test/vkml`).
  Pico **376 MB vivos**: imagens RGBA8 sem mips (2400x2100, 2048x2048, 14×480x1200, 10×1024x512, 8×800x700…) + buffers ~150 MB
  (staging 3×16+19 MB, 3×16 MB uso geral, 32 MB vértice/índice). `DM_VK_STG_POOL=0`: **sem ganho** (384 MB vivos na morte, ~125 s).
- Host `97069a04` (= bdc8bc2b + `src/dmpatch/ce-patches.py`, `DM_CE_TEXSTAT=1`; anterior guardado como `ce-nvn.bdc8bc2b`):
  **nenhuma textura BC** — 63 texturas NVN 0x25 RGBA8 nativas = ~221 MB (172 MB com flag 0x8, 24 MB 0x9 = janela). Sprites/atlas de pixel art sem compressão.
  As flags NVN não separam sprite de alvo de render (0x8 = compressible em tudo).
- **Opções para cortar (não iniciadas; decisão do usuário: só documentar, 06/12):**
  1. Sprites RGBA8 → RGB5A1 16 bits no host (~85–110 MB a menos); recriar em 32 bits a textura que virar alvo de render (há mecanismo parecido
     no `vt_create`, "made again with storage use"). Recomendada: perda de cor pequena em 640x480, risco de faixas em degradês.
  2. Sprites com metade de largura/altura (~130–165 MB a menos): some pixel de pixel art e quebra `textureSize`/`texelFetch`. Arriscada.
  3. Liberar a cópia da textura no pool do guest após o upload (alivia zram): conflita com o rastreio de escrita (`nvn_dirty_protect`). Mais delicada.
  Os ~150 MB de buffers do host (staging/arena 16 MB, GC 32 MB: `SP_KEEP`, `ar_new`, `GC_BLOCK` em gfx_vk*.c) são outra frente, não medida a fundo.
- Estado do R36S: ES ativo, zram0 512 MB só, volume 0; host novo `97069a04` no cartão (`ce-nvn.bdc8bc2b` ao lado).
