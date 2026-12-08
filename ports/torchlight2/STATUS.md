# Torchlight II (Switch → R36S) — estado

**Resumo (07/12/2026):** Switch 1.0.5, NVN → DroidPlay/Vulkan. No R36S: título, menus e criação de personagem renderizam em 640x360 a 6–8 q/s
(driver malisx2; a libmali trava a GPU). **Fase não carrega: OOM** mesmo com zram de 1,5 GB. Próximo: RG43H. Detalhes abaixo.

## 07/12/2026 (madrugada) — triagem, perfil, host e shaders

- Pedido: port para o **R36S** pela rota Switch; usuário dormindo, autonomia total.
- Entrada: `<Downloads>/Torchlight 2 [NSP]` — base `010090400D366000` v0 + atualização v327680 (**1.0.5**); DLC Yapper não usado.
  Completude conferida pelos hashes de pedaços do `.torrent` (266/266). SHA-256 dos NCAs ok contra o cnmt (`swpkg.py nsp --hash`).
- Extração: `scripts/wsl/preparar-switch.sh` (nx_extract, chaves do console do usuário) → `gamedata/switch/{ExeFS,romfs}`
  (ExeFS 19 MB, RomFS 1,9 GB; **dados do jogo, nunca distribuir**).
- ExeFS (`experiments/exefs.txt`): `main` build-id `a0c6c2d22dea7933bccce074c54e1b0f` (engine Runic/Ogre, `Torchlight.nss`), imagem 147 MB
  (bss 111 MB); `sdk` SDK 8; `subsdk0` = `multimedia` (vídeo). **Gráfico = NVN** (`nvnBootstrapLoader` no main; sem `opengl`).
  → rota **DroidPlay NVN → Vulkan** (mesma do Chained Echoes/Absolum), não a do runtime NextOS.
- RomFS: `PAKS/` 1,4 GB (DATA*.PAK + .MAN), `MUSIC` 364 MB OGG, `MOVIES` 182 MB MP4, `PROGRAMS/` **64 shaders GLSLC soltos** (.NVN:
  pipeline fixo emulado, pós-processamento, skinning por compute).
- Perfil `profiles/010090400D366000/game.tsv` (profile_guess: SDK 8, sys_resource 0, pool 3,2 GB).
- `patch_nso` parava numa tabela de saltos nova (main+0x19e0a6c: base copiada `mov x0,x18` e `ldrsw x18,[x18,..]`) →
  detector `jump_base_copied` em `src/dmpatch/tl-patches.py` (aplicado no checkout do DroidPlay `f9c4792d` pelo `prepare-nvn.sh`; tentado
  só depois de todos os outros; reverter com `git checkout dm/tools/patch_nso.py`). main/subsdk0/sdk patcheados.
- Host: `scripts/wsl/build-nvn.sh` (cópia do Chained Echoes) → `build/bin/tl-nvn` sha256 **0d910491**…, 0 falhas, 0 indefinidos.
- Shaders: `scripts/wsl/shaders-tl.sh` → **64 traduzidos, 0 falhas**, 7,3 MB em `build/nvn/spv` (derivado do jogo, não distribuir).
- Aparelho: R36S `dArkOSen-r36` em **<IP do console>**. Envio: `scripts/enviar-r36s.sh <ip> [romfs]`; teste: `scripts/r36s-boot.sh <s>`
  (cópia do Chained Echoes; para/religa o ES, volume 0, RSS/zram a cada 5 s; `ZX=`/`VMTUNE=`/`DM_EXTRA=`).

## 07/12/2026 (madrugada) — R36S: título, menus e criação de personagem; muro de RAM na fase

Evidência: capturas em `captures/2026-12-07-*` e `captures/s-t*.png` (PNG do quadro apresentado, pelo host; **o usuário não viu na tela**).
Teste: `scripts/r36s-boot.sh` copiado para `~/tl-boot.sh` (R36S `<IP do console>`), volume 0, ES religado no fim.

Correções, na ordem em que apareceram (todas em `src/dmpatch/tl-patches.py`, aplicadas por `prepare-nvn.sh`/`build-nvn.sh`; reverter com
`git -C ~/sw/droidplay-core checkout dm/tools/patch_nso.py dm/host/hle_fs.c dm/host/hle_bigstack.c`):
1. **OOM em 15 s**: o jogo lê o `DATA.PAK` inteiro (1,15 GB) para o heap num único `ReadFile` (log com pool de 1 GB: `FATAL ERROR! Failed to
   allocate 1150691887 bytes`). → `DM_READ_MMAP_MB=64`: leitura ≥ 64 MB vira `mmap(MAP_PRIVATE|MAP_FIXED)` do arquivo sobre o buffer
   (páginas de arquivo, descartáveis). Buffer e offset alinhados a página (in-page 0). Só o DATA.PAK passa do limite (com 4 MB, só +SPLASH.XTX).
2. **SIGSEGV em `sdk+0x331f44` (`nn::os::GetTlsValue`, addr 0x1f8)**: x18 voltava apontando para a pilha (sp−0x1740) depois da primeira arena
   Vulkan. glibc/libmali não são compilados com `-ffixed-x18`. → `dm_bigstack_enter` guarda x18 no quadro e o recarrega após
   `dm_bigstack_top` e após a implementação, nos dois caminhos (o sem troca de pilha virou chamada; `dm_bigstack_caller` devolve o retorno do
   jogo por `t_bs_ra1`). Também `dm_slots_thread_init()` depois do mmap do item 1.
3. **GPU perdida (device lost) no 1º quad** com a libmali r13 do sistema: envio de 26 s, depois 8,7 s. Descartados por teste: laço do VS
   (`vs-loopclamp.py`, sem efeito), capacidades GroupNonUniform sem uso (sem efeito), índice fora do cbuf (o índice passa por UMin 2),
   amostragem de textura (PS só com `texture()` não trava). PS de cor fixa não trava. **Com o malisx2 0.6.1 (`VK_ICD_FILENAMES=
   ~/malisx2pkg/icd.json`) nada trava** → bug da libmali r13 com os PS `FIXEDFUNCTION*` traduzidos. Originais em `build/nvn/spv-orig`.
4. **Resolução**: o jogo escolhe 1920x1080/1280x720 por `oe::GetOperationMode` (não usa GetDefaultDisplayResolution). `DM_OPMODE=0` + cortes
   em `profiles/010090400D366000/patches.py` (gerado por `scripts/gen-res-patches.py`, 6 MOVZ em main+0x131720/0x7264c8/0x199418c) →
   **640x360**, interface correta.

Medido (malisx2, 640x360, GPU 400 MHz):
- Título 1080p 1,2 q/s → 720p 2,7 → **640x360 5,2 q/s**; menus/criação **6–7,7 q/s**. Perfil (prof_now): título = passe 640x360 com 360 draws /
  357 mil vértices 111 ms; em menu: passe 640x360 35 ms + passes 512x512 (sombra/blur) 28+23+10+10 ms → GPU ~108–126 ms.
- Navegação real por `DM_CTL` (`scripts/r36s-tlk.sh`, captura a cada passo): título → menu → Settings (sem opções gráficas) → New Character
  (Berserker "Maxwell") → pet → dificuldade → **personagem criado e salvo** (`~/tl-test/save/`).
- **Muro: RAM.** Heap anônimo do jogo ~560 MB já no menu (o resto do swap: ~110 MB host/driver, 38 MB `[heap]`). Ao iniciar a fase:
  OOM com zram extra de 768 MB (~340 s) e **também com 1536 MB** (~180 s: RSS 390 MB + 402 MB físicos na zram de 1.043 MB lógicos + ~340 MB de
  páginas de arquivo/driver > 895 MB). Temperatura 82–89 °C.

Veredito parcial: código, shaders e imagem ok no R36S; **não carrega uma fase em 1 GB** neste caminho, e 6–8 q/s não é jogável.

Próximos (em ordem):
1. **RG43H (2 GB, Mali-G52)**: mesmo build deve carregar a fase; medir fps e RAM lá (testar libmali g29p1 e malisx2 não se aplica ao G52).
2. R36S, memória: medir cópias duplicadas de textura (pool NVN no heap do jogo + imagem na GPU) e liberar a cópia do guest depois do upload;
   achar o maior consumidor do heap do jogo (DM_MEMSTAT / peek nos pools).
3. R36S, GPU: passes 512x512 (sombras) = ~45% da GPU em menu → cortar no jogo ou reduzir; GPU 600 MHz (−18% medido no Animal Well).
4. Som (`DM_AUDIO=1`, nunca testado aqui), controle físico (front usa `/dev/input/event2`), launcher/pacote.

## 07/12/2026 (manhã) — fase carrega com heap em arquivo; censo do heap

R36S agora em **<IP do console>** (mesma chave). Host no console sha256 `60a1a148` (inclui `DM_GUEST_FILE` no Linux, de `tl-patches.py`).
- Não registrado antes: com **`GF=1`** (heap do guest em arquivos esparsos no btrfs `~/tl-gf`, `r36s-boot.sh`) a **fase carrega e roda**
  (captura do host `captures/gf2/shot_3121.png`: Echo Pass, personagem, HUD, minimapa; 900 s sem OOM, MemAvailable ~330 MB).
  Custo: o heap todo é `MAP_SHARED` → toda página suja volta ao cartão: **~7 MB/s contínuos** na fase (5,7 GB em 15 min) e paradas:
  quadro p50 58 ms, **p95 300 ms**; GPU 50 ms/quadro (teto ~20 q/s). Não serve como solução final (desgaste do cartão, travadas).
- Kernel 4.4.189: sem writeback da zram e sem swapfile no btrfs; swap por loop já travou o R36S (Swords of Ditto) → só reduzir memória.
  (No 4.4 o TRIM conta como escrita em `/proc/diskstats`: saltos de dezenas de GB no `wr_mb` são o descarte dos arquivos anteriores.)
- Censo (`scripts/r36s-census-run.sh` + `r36s-census.py`, lê os arquivos do heap por `/proc/PID/fd`; dados em `experiments/census-0712/`),
  fase aos 480 s: heap tocado = **797 MB com dados + 186 MB zerados**; zlib-1 → 316 MB.
  - Pools NVN (44, 367 MB reservados; 4×64 + 2×20 MB `0x22` = textura/buffer, `0xa2` = alvos, pequenos): 257 MB dados + 131 MB zero → zlib 68 MB.
  - Fora dos pools: 540 MB dados + 54 zero → zlib 247 MB; maior bloco 108 MB quase incompressível (86 MB zlib, perfil de textura BC).
  - Resolução de render já é 640x360; alvos de render pesam pouco → reduzir resolução não resolve a memória.
- Sem GF e sem zram extra o `mmap` de 1,1 GB do DATA.PAK falhava (ENOMEM: mapeamento privado gravável conta no commit, overcommit 0)
  → leitura antiga → EFAULT → SIGSEGV (rc 139 no título). Corrigido com `MAP_NORESERVE` em `tl-patches.py` + `hle_fs.c`; host novo
  `build/bin/tl-nvn` sha256 **25402c1e** (compilado, **não enviado/testado** ainda).
- Clocks: os testes rodaram com GPU 400 MHz (ondemand) e DDR 528. O port do Infernax de terceiros fixa GPU 520 + DDR 666 com guarda
  térmica (`port-knowledge/entries/nvn-gles-vs-droidplay-vulkan.md`). `scripts/r36s-clocks.sh pin|restore` pronto; A/B no título pendente.
- Censo com hash de páginas (duplicatas heap×pool) escrito (`r36s-census.py`), execução 3 não gravou resultado: repetir.

## Validação

local: perfil/patch/host/shaders ok · aparelho: título/menus/criação por captura do host · imagem na tela: não vista pelo usuário ·
som: não testado · controle físico: não testado (só teclas injetadas) · saves: grava (personagem criado) · fase: **OOM no R36S**

## RG43H — instalado no cartão (07/12/2026 noite), não testado
- `ports/torchlight2` (bin `tl-nvn` sha256 `60a1a148`, `nvn/`, `spv/` do R36S; `romfs/` de `gamedata/switch/romfs`, igual ao do R36S)
  + lançador `Torchlight II.sh` (cópia em `dist/`): DM_AUDIO=1, MALLOC_ARENA_MAX=2, sem GF/zram (2 GB), Select+Start por `exitwatch.py`,
  log em `ports/torchlight2/log.txt`. Vulkan = libmali g29p1 do RG43H (nunca rodou aqui). Entrada física não conferida no RG43H.
