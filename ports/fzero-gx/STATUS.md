# Estado do projeto — F-Zero GX (fzerogx)

- Atualizado em: 17/12/2026
- Objetivo: F-Zero GX nativo em Linux ARM64 (RG43H primeiro), a partir do decomp. Concluído = corrida jogável com imagem, som e controle confirmados pelo usuário.
- Base: `src/` = FZeroGX-nx (Thaolia, MIT), commit fbae94a (16/12/2026); submódulo `third_party/fzero-gx-decomp` 4dc02337c (licença própria, ver LICENSE dele).
  Port nativo de Switch: C do decomp compilado para AArch64 + camada de plataforma + renderizador GX→deko3d. 60 fps no Switch (EFB 1x).
- Dados: ISO do usuário `gamedata/GFZE01.iso` (ID GFZE01, sha1 cc3beb4ae027eae208d4ffb00eaa13674f56d25e), convertida de RVZ com DolphinTool
  (pacote npm `dolphin-tool`, emmercm). Só GFZE01 funciona no decomp (PAL não inicia). Nunca distribuir.

## Análise (17/12/2026, só leitura)

Camada de plataforma em `src/src/` (~22 mil linhas):

| Parte | Linhas | Dependência Switch | Trabalho p/ Linux |
|---|---|---|---|
| platform/gx (GX → GPU) | 7.775 | deko3d só em `gx_dk.c` (2.793 linhas, 173 chamadas dk*) | reescrever `gx_dk.c` em GLES 3.x; resto (FIFO, TEV, texturas) é portável |
| uamc + shaders | — | compilador `uam` (deko3d) | gerar GLSL ES no lugar |
| platform/ax (áudio) | 998 | `ax_out.c` (audren) | saída SDL2 |
| platform/pad | 648 | `pad_nx.c` (hid) | SDL2 GameController |
| card, dvd, os, vi, ar, mtx | ~4.250 | pouco (fs/threads) | POSIX |
| launcher | 7.549 | UI, watchdog, clock, perfil Switch | launcher mínimo SDL2 (escolher ISO, rodar) |

Conclusão: **viável**. O decomp já foi tornado portável para LP64 AArch64 (tipos, layouts), que é a parte difícil; Linux ARM64 tem a mesma ABI de dados.
O núcleo do trabalho é um `gx_gles.c` equivalente ao `gx_dk.c` (o vgx do NSMBW é referência de GX em GLES).

## Plano (sem console até o passo 4)

1. Build host x86-64 no WSL com SDL2 + GL/GLES (áudio stub), até carregar a ISO.
2. Backend `gx_gles.c` (substitui `gx_dk.c`) até menu e corrida com imagem por captura.
3. Áudio SDL2, pad SDL2, saves no `.raw` de memory card.
4. Cruzado aarch64 → RG43H; medir fps/RAM/temperatura; R36S depois.

## Passo 1 — andamento (17/12/2026)

- WSL Ubuntu-26.04: clone em ext4 `~/fzerogx/src` (fbae94a); tem gcc, clang, aarch64-linux-gnu-gcc, ninja, SDL2 2.32.10, EGL 1.5, GLES 3.2. Falta meson (só p/ uam, não usaremos).
- `make test` (testes de PC do próprio projeto) compila e passa no WSL: GX (gp/xf/tev/texture/frame/api), OS, DVD, VI, AX, AR, card.
- Jogo com GCC do Linux: `linux/compile_game_linux.py` (envolve `src/tools/compile_game.py` sem alterá-lo; tira `-mtp=soft`/`-D__SWITCH__`).
  aarch64-linux-gnu-gcc: **3863/3865**; gcc x86-64: 3862/3865. Falhas = as mesmas do Switch (`dol/av/mmu.c` substituído por `os_mmu.c`;
  `dol/data/lbl_80095EC0.c` precisa do `.inc` extraído do DOL pelo dtk) + `dol/printf.c` só no x86-64 (va_list). Saída: `~/build/fzlinux-*`.
- Dependências de Switch fora do launcher (contagem de usos libnx): `gx_dk.c` 40, `ax_out.c` 8, `compat/fzgx_platform.c` 8, `gx_game.c` 7,
  `launcher/game_run.c` 5, `pad_nx.c` 4, `gx_gp.c` 2, `pad.c` 1. Todo o resto da camada é C portável.
- Próximo: `linux/` com `main_linux.c` (SDL2, no lugar do launcher), `fzgx_platform` POSIX, `ax_out_sdl.c`, `pad_sdl.c`, `gx_gles.c` vazio
  (só limpa a tela), `game_archive.py` sem script libnx → ligar ELF aarch64 e x86-64; meta = log do jogo lendo a ISO.

## Passo 1 — FEITO (17/12/2026 tarde): o jogo roda no Linux x86-64 (WSL)

- Camada Linux em `linux/` (nossa): `nxshim/switch.h` (Thread→pthread, Mutex, svc*, tick em ns), `main_linux.c` (SDL2: ISO por argv,
  pad teclado+GameController na porta 1, áudio pelo sink 48 kHz do `ax_out.c` ramo host, Select+Start/Esc sai), `gx_gles.c` (mesma
  interface do `gx_dk.h`; por ora só consome a fila, limpa e apresenta), `stubs_linux.c` (clock/watchdog/cpuprof).
  Arquivos do FZeroGX-nx usados SEM alteração, inclusive `game_run.c`, `gx_game.c`, `log.c`.
- Build: `ARCH=x86_64 bash linux/build_linux.sh` no WSL (`tools_linux.py` envolve `link_game.py`/`game_archive.py`; `linkscript_linux.py` = script
  padrão do ld + seções `.fzgx_rel_<mód>_data/_bss` + `__got_start__/__got_end__`). Precisa `-Wl,--gc-sections` (como o switch.specs):
  sem ele sobram 4 referências de tabelas mortas (OnReset_Pad, SPEC2_MakeStatus, fn_80025D00/28).
  Resultado: `~/build/fzlinux-x86_64/fzerogx` 7,7 MB; 3792 objetos do jogo, 0 indefinidos.
- Execução (`scripts/wsl-run.sh`, 40 s, llvmpipe GLES 3.2): monta GFZE01, carrega a imagem do main.dol, entra no main, abre
  `fze.title.rel`, sons (`PACK0.bin`), e a demonstração da pista 13 (st13, COLI_COURSE13, naves); estado mode 10/submode 154 estável;
  VI 60 Hz (119–121 esperas/2 s), áudio 400 callbacks/2 s (= 5 ms, correto). Sem queda. Log: `~/fzrun/fzerogx.log`.
  Imagem: ainda NENHUMA (renderizador só limpa). Som: não ouvido.
- Próximo (passo 2): `gx_gles.c` de verdade — portar o `gx_dk.c` (2.793 linhas; ubershaders XF/TEV em `src/platform/gx/shaders/*.glsl`
  + `gx_*_core.inc`, que já são GLSL) para GLES 3.x; captura PPM (`fzgx_dk_capture_next`) para provar imagem sem console.
## Passo 2 — EM ANDAMENTO (17/12/2026 fim de tarde): renderizador GLES, imagem ainda preta

- `linux/gx_gles.c` reescrito como port do `gx_dk.c`: ubershaders do projeto montados em tempo de execução para GLSL ES 3.20
  (`#version 320 es` + precisão, locations dos varyings tiradas, bloco TEV no binding 1, y negado e z = 2*zc - w no xf),
  EFB = FBO 640x528 RGBA8 + D24S8 com linha 0 = topo (como deko3d), cache de texturas (decode RGBA8 via `fzgx_tex_decode`,
  hash por época como o gx_dk), amostradores por chave, cópias de EFB pelo `copy.frag` do projeto, cópia de tela = blit invertido.
  Sem pacotes de shaders especializados; sem logic op e LOD bias (GLES não tem). Shaders copiados p/ `~/build/fzlinux-x86_64/shaders`.
- Compila, liga, shaders compilam no Mesa llvmpipe sem erro GL; quadros apresentados (título: 120 desenhos, ~40 texturas).
- **Bloqueio: EFB sai 100% preto.** Diagnósticos (variáveis em `gx_gles.c`, script `scripts/wsl-diag.sh "VAR=1 ..."`, `T=16` p/ passar
  da tela vazia do quadro 300; `scripts/ppm_colors.py` lê a captura):
  - `FZ_SANITY` (limpa verde): leitura do EFB OK.
  - `FZ_RED` (frag vermelho), `FZ_NOCULL`, `FZ_NODEPTH`, `FZ_NOSCISSOR`, `FZ_CCW`, `FZ_ZNUDGE` (z*0,999) — cada um SOZINHO: preto.
  - `FZ_RED+FZ_DBGVERT+FZ_NOCULL` (posição do atributo): vermelho aparece; com DBGVERT+CCW: preto.
  - Referência CPU (`fzgx_xf_eval`) do vértice 0: clip (0.22, 0.63, -1, 1) → na tela, z no plano próximo.
  - `FZ_XFCOLOR+NOCULL` (cor = saída do XF na GPU): x/w ≈ -0,7, y/w ≈ 0,62, w > 0 → XF da GPU correto.
  - Hipótese viva: z exatamente no plano próximo (-w) E culling juntos. Teste interrompido a pedido do usuário:
    `FZ_RED+FZ_NOCULL+FZ_ZNUDGE`, `FZ_ZNUDGE+FZ_CCW`, `FZ_ZNUDGE`. Rodar esses três primeiro.
  - Se ainda preto: conferir `glDepthRangef`/viewport (vp 0,0,640,448), e se o 1º estado (alfa 0, blend) é só fade e a tela é preta de verdade
    (comparar com captura de quadro mais tarde / após apertar Start via `auto_input`).
- Build: `build_linux.sh` agora sempre recompila `linux/*.c` (datas /mnt/d × WSL enganavam o -nt).

- Depois: `ARCH=aarch64` (o compile_game já passa 3863/3865), pacote, RG43H. O cartão do console fica no PC quando chegar a hora (usuário, 17/12). Aparelho: nenhum usado.
- Bloqueio atual: nenhum.
