**02/12/2026 (sessão 7): laço de eventos do runner achado** (perf -g: Step `0xa015280` ~39%, Draw `0xa015560` ~49% do quadro). **`CC_DRAWSKIP=N`** (padrão desligado) desvia o desenho da sala (`bl 0x9fdc610` em `0xa0155c8`) e desenha 1 de N+1 quadros, Step em todos: N=1 → **~47 passos/s** (0,78x, imagem ~23 fps), N=2 → **~51** (0,86x, ~17 fps); substitui o CC_FRAMESKIP (41). Imagem correta por captura. Binário `b2a75f93` no R36S, lançador sem mudança. Falta o doster00 testar (`CC_DRAWSKIP=1` no port.env). Registro: `experiments/2026-12-02-r36s-drawskip.md`.

**02/12/2026 (sessão 6): perfil no R36S** = principal 100% CPU, 30 ms/quadro: código do jogo (main.text) 54%, Mali 24,5%, GL nos shims ~8 ms. **`CC_FRAMESKIP=1`** (pula desenho/apresentação em quadros alternados, padrão desligado): 29,5 → **~41 passos/s** (jogo ~0,7x), imagem ~20 fps, conferida por captura. Binário `70099dfe` no R36S. Falta o doster00 comparar (pôr `CC_FRAMESKIP=1` no port.env). Registro: `experiments/2026-12-02-r36s-perfil-frameskip.md`.

**02/12/2026 (sessão 5): RODA NO R36S** (por captura; falta o doster00 jogar). Memória resolvida: RomFS alinhado + leituras grandes
mapeadas do arquivo (`CC_ROMFS_MMAP`, padrão) e páginas de textura pela metade (`CC_TEX_HALF=1`, automático com < 1,5 GB).
Título 60 fps, fase ~29,5 fps (28,6 sem a thread de apresentação), MemAvailable no jogo ~450 MB. Binário `3fd29bcc`;
**doster00 (02/12): no R36S o jogo parece em câmera lenta (~0,75x)** → a lógica do GameMaker anda por quadro (60 passos/s), não por tempo; a ~30 fps o jogo anda a meia velocidade. Próximo: perfil (XX_PROF/perf) e pular desenho em quadros alternados. **exige o romfs.section novo (`c1c2662…`) também no RG43H**. Registro: `experiments/2026-12-02-r36s-memoria.md`.

# Estado do projeto — Crypt Custodian

**02/12/2026 (sessão 4): fase 37,4 → 56 fps** (48–56 andando/trocando de sala; título 60) com **apresentação em thread
própria** (`src/cc/cc_present.h`, padrão ligado, `CC_PRESENT_THREAD=0` desliga). Causa medida: o `eglSwapBuffers` do libmali
espera todo o trabalho enviado (futex ← `mali-cmar-backend`), então CPU e GPU (51% ocupada) andavam em série. Imagem
conferida por captura. Binário `155b12cc` no console, lançador sem mudança. Teto agora = CPU da principal (~17,7 ms).
Registro: `experiments/2026-12-02-present-thread.md`.

**02/12/2026 (sessão 3): fase 29 → 37,5 fps, título 60 fps** renderizando na largura do painel (1024x576, lançador
`32cf064d`). O teto não era o kernel_mutex (a principal espera 0,4%), e sim o `eglSwapBuffers` do Mali esperando a GPU
(CPU ~19 ms e GPU em série). Resolução agora automática pelo painel (binário `bffa65e5`, lançador `b585b5f6`; `XX_RENDER_SCALE` opcional no port.env, 0.85 = 42 fps). Falta o doster00 sentir o ritmo. Registro: `experiments/2026-12-02-mutex-e-resolucao.md`.

**02/12/2026 (sessão 2, fim): JOGÁVEL no RG43H, imagem e save confirmados pelo doster00**; controles ok por enquanto. Vibração sem espera: fase 11 → 28,5 fps; áudio sem underrun (estalo a reconfirmar). Teto atual ~29 fps = thread principal dorme 36% no mutex global do runtime (não é CPU, vsync nem núcleos). Lançador `CryptCustodian.sh` + binário `d73cfb7f` no console. Registro: `experiments/2026-12-02-titulo-ao-jogo.md`.

**02/12/2026 (noite): chega à TELA DE TÍTULO no RG43H** (só por captura; falta o doster00 ver). Título a 13 fps, carregamento ~130 s, RSS 1,23 GB. Registro: `experiments/2026-12-02-runtime-titulo.md`. Rota do PC arquivada.

## Rota atual: Switch NSO nativo (como o Aggelos)
Triagem completa: `experiments/2026-12-02-switch-triagem.md`.
- Entrada: `C:/Users/usuario/Downloads/Crypt Custodian [NSZ]` (torrent, estudo apenas, nunca distribuir), base v0 + update v196608 = **1.0.3**.
- Preparação: `scripts/wsl/preparar-switch.sh` (NSZ → NSP por `tools/switch/nsz2nsp.py`, SHA-256 ok; `nx_extract` com as chaves do doster00)
  → `gamedata/switch/{ExeFS,romfs}`.
- `main` build-id `1e365424…` = runner GameMaker **2024.4.0.168** YYC já AArch64; `subsdk0` = `opengl` (EGL + GLES por
  `eglGetProcAddress`, **não NVN**); shaders GLSL ES; .bss 3,5 MiB (imagem 111 MiB); áudio por audout.
- Serviços novos em relação ao Aggelos (stub): `nn::ec`, `irsensor`, rede (socket/ssl/nifm), `swkbd`, `nn::ro` (sem NRO), `movie::` (2 mp4).
- Riscos: RAM (171 texturas BZ2+QOI = 868 MiB RGBA no pior caso + `audiogroup1.dat` 316 MB), ritmo do runner no A53.
- Alvo: RG43H (2 GB). R36S (1 GB) provavelmente não cabe; medir antes de prometer.

### Situação
| Item | Estado | Evidência |
|---|---|---|
| Boot até o título | **ok por captura** (logo, START/OPTIONS/CREDITS, 16:9 com faixas) | `captures/title/shot-140.png` |
| Desempenho | título 13,3 fps; carregamento 3–20 fps, ~130 s até o título | `XX_FPS` no `reports/run.log` |
| Memória | RSS 1,23 GB (RG43H 2 GB ok; R36S não cabe) | `reports/mem.log` |
| Som | 2 `audout` 48 kHz consumindo, underrun ~4%; **não ouvido** | `AUDOUT_HOST_PROFILE` |
| Controle | ok pelo doster00 (jogar mais); confirmar = BTN_EAST | 02/12 |
| Saves | **ok pelo doster00** | 02/12 |
| Vídeos mp4 | não testados | |

### Como construir e testar
- Dados (do jogo, nunca distribuir): `scripts/wsl/preparar-switch.sh` → `scripts/wsl/preparar.sh` (RomFS cru + `build/guest`).
- `bash scripts/deploy-test.sh <s> [env]` (Git Bash): compila no WSL, envia `bin/cryptcustodian-nx`, roda `run-test.sh` no RG43H
  (`AGG_SHOTS`, `AGG_INPUT`, `AGG_PERF_AT`); capturas em `/tmp/cc/*.rgb` → `scripts/rgb2png.py`. `NOBUILD=1` pula a compilação.
- Remendos do runtime só em `src/tools/build.py` (âncoras com contagem) e `src/cc/`; `src/nextos` não se edita.
- Console: `/roms/ports/cryptcustodian/{bin,data,saves,reports}` (dados do doster00 para teste). Binário atual sha256 `74a53f5c…`.

### Próximos passos
1. Passar do título: injetar A/START depois de ~150 s e capturar a cada 10 s (stubs novos conforme o log: `ec`, `swkbd`, `movie`…).
2. `perf` no título (13 fps) e no carregamento: achar o gargalo antes de mexer (flush por draw do Aggelos não foi copiado).
3. Som/controle/saves com o doster00; lançador `.sh` estilo `dist/Aggelos.sh`.

---

## (Arquivado) Rota PC — PAUSADO em 01/12/2026

## Jogo
- GOG 1.1 (93566), instalador em `C:/Users/usuario/Downloads/setup_crypt_custodian_1.1_(93566).exe`.
- Extraído no WSL: `~/ports-work/cryptcustodian/extract` (CryptCustodian.exe 36 MB x86-64, data.win 183 MB).
- GameMaker **YYC** (sem CODE/VARI/FUNC), bytecode 17, GEN8 2.0.0.0, chunks PSEM/PSYS/FEAT/FEDS → runner ~2023–2024
  (versão exata não identificada). gmloader-next sozinho não serve.

## Rota estudada: YYC traduzido + runner ARM oficial
Análise completa: `D:/Projetos/claude/port-knowledge/entries/recomp-estatica-pc-x86-64.md` (medições 2 e 3).

- 7.656 funções `gml_*` = 74% do código; chamam só 254 funções fora delas (107 do runner) + vtable `[reg+8]/[reg+0x10]`
  (= `InternalGetYYVarRef`/`…L`, confirmado pelos cabeçalhos oficiais).
- Runtime oficial (IDE GameMaker LTS 2026 do doster00, `C:/ProgramData/GameMakerStudio2-LTS2026/Cache/runtimes/runtime-2026.1.1.30`):
  `yyc/include` (cabeçalhos), `yyc/android/arm64-v8a/lib/libyoyo.a` (runner YYC ARM64, espera `InitLLVM`),
  `android/.../libyoyo.so` (VM, exporta a mesma API).
- Plano: traduzir gml_* + auxiliares + tabelas (Recomp-Framework como base) → pontes Win64→AAPCS64 e vtable +8→+0x10 →
  ligar ao `libyoyo.a` da **mesma versão** → `libyoyo.so` YYC → gmloader-next. Ferramenta roda no PC do jogador;
  distribuímos só ferramenta/loader (ideia do doster00).

## Estimativa dada (01/12)
3–6 semanas de trabalho ativo, chance ~40–50% de chegar a jogável. Riscos: runtime da versão exata indisponível,
exceções C++ MSVC no código YYC, desempenho no A53.

## Ao retomar (ordem)
1. Etapa 1 (1–2 sessões): identificar a versão exata do runner (comparar o .exe com runners Windows de versões
   candidatas), obter o runtime dela pela IDE do doster00 (módulo Android = escolher Android como destino num projeto
   vazio), comparar layout RValue/YYObjectBase MSVC × clang. Ponto de parada se a versão não estiver disponível.
2. Etapa 2: uma função gml_* traduzida rodando dentro do runner ARM (primeiro no PC).
3. Jogo até o título; 4. jogável (som, controle, saves, desempenho).

Ferramentas: `D:/Projetos/claude/tools/recomp/pe_triage.py`, `yyc_scan.py` (rodar com `python3 -I` no WSL, Capstone 5).

- 02/12/2026 (noite): doster00 jogou Crypt Custodian no RG43H com a apresentação em thread e disse que ficou ótimo (sem queixa de ritmo/atraso). Próximo: avaliar no R36S (IP não respondeu na 1.ª tentativa: $CONSOLE_IP/1.8/1.10).

**02/12/2026 (sessão 8): CC_DRAWSKIP=1 ligado por padrão no lançador** quando RAM < 1,5 GB (R36S), junto com CC_TEX_HALF. Instalado em /roms/ports/Crypt Custodian.sh ($CONSOLE_IP, confirmado por grep). Anteriores: dist/CryptCustodian.sh.before-drawskip e '/roms/ports/Crypt Custodian.sh.before-drawskip'. Não rodado no aparelho nesta sessão; falta o doster00 jogar (ritmo × fluidez). Override: CC_DRAWSKIP=0/2 no port.env.

**02/12/2026: doster00 aprovou CC_DRAWSKIP=1 no R36S** ("bom do jeito que tá"). Fica como padrão do lançador para RAM < 1,5 GB.
