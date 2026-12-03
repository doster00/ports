# 02/12/2026 — Triagem da versão de Switch (NSZ)

Entrada: `C:/Users/usuario/Downloads/Crypt Custodian [NSZ]` (torrent: **estudo apenas, nunca distribuir**).
Base `0100A4601ECA8000` v0 + atualização `0100A4601ECA8800` v196608 = versão de exibição **1.0.3** (o GOG é 1.1).

## Como chegou ao ExeFS/RomFS
1. NSZ → NSP com `D:/Projetos/claude/tools/switch/nsz2nsp.py` (novo; sem chaves: o NCZ guarda as seções decifradas +
   chave/contador de cada seção; basta descomprimir zstd e recifrar AES-CTR). Conferência: `swpkg.py nsp --hash` deu
   **tamanho e SHA-256 ok** nos 8 NCAs contra os dois `.cnmt.xml` → conversão exata.
2. `nx_extract` com `~/sw/keys/prod.keys` (console do doster00), igual ao Aggelos. Script: `scripts/wsl/preparar-switch.sh`.
   NSPs temporários em WSL `~/ports-work/cryptcustodian/nsp/` (apagáveis); saída em `gamedata/switch/{ExeFS,romfs}` (dados do jogo).

## Resultado (`swpkg.py exefs`)
| Módulo | build-id | Conteúdo | .bss |
|---|---|---|---|
| main | `1e3654246973b2399ec43cf99d4f9f5d959d5833` | **runner GameMaker YYC para Switch** (`llvm-switch`, `SDK MW+YoYoGames+GameMaker_Studio_2-2024.4.0.168-Release`), text 35 MiB, 9.602 strings `gml_*` | 3,48 MiB |
| sdk | `311deab1…` | nnSdk | 0,81 MiB |
| subsdk0 | `5f7bd715…` | **`opengl`** (GL/EGL da NVIDIA; importa 1 símbolo nvn internamente) | 0,38 MiB |
| subsdk1 | `2f9e7f4e…` | `multimedia` (`movie::`) | 1,10 MiB |
| rtld | `ccd8d2e0…` | | 0 |

- Imagem de todos os módulos: **111,3 MiB** (Aggelos tinha .bss de 504 MiB; aqui não precisa de zero preguiçoso).
- **Gráfico: OpenGL, não NVN.** O `main` importa só 9 funções EGL (`eglGetDisplay … eglSwapBuffers`, `eglGetProcAddress`);
  todo `gl*` vem por `eglGetProcAddress`. A tabela de nomes no `main` é de **GLES** (OES/EXT/QCOM/NV, `glClipControlEXT`):
  o runner usa o caminho GLES do GameMaker, não GL desktop.
- Shaders: 23 no `SHDR` do `game.win`, **GLSL ES** (`precision mediump float`, `gl_FragColor`), sem `#version` → o Mali compila como estão.
- Áudio: `nn::audio` **AudioOut** (`audout:u`), não audren.
- Serviços (NPDM pede 49; os que o código importa de fato): fs (save, `MountAddOnContent`, `MountCacheStorage`,
  `MountTemporaryStorage`), hid (npad, vibração, six-axis, touch, mouse/teclado), oe/applet, account, audio (audout), vi, os.
  Novos em relação ao Aggelos, a responder com stub: `nn::ec` (loja), `nn::irsensor`, `nn::socket`/`ssl`/`nifm` (rede),
  `nn::swkbd`, `nn::ro` (carrega NRO; o RomFS não tem nenhum), `movie::` (2 vídeos `ghost*laughter*.mp4`).
- RomFS 496 MB: `game.win` 177 MB (YYC: sem CODE; GEN8 bytecode 17; TXTR 75 MB = 171 páginas **BZ2+QOI** `2zoq`,
  43 de 2048×2048, 868 MiB se todas descomprimidas em RGBA), `audiogroup1.dat` 316 MB, `audiogroup2.dat` 5 MB, 2 mp4, `.bnvib`.

## Comparação de rotas
| | PC (YYC x86-64 traduzido + `libyoyo.a` ARM) | **Switch (NSO nativo, como o Aggelos)** |
|---|---|---|
| Código do jogo | traduzir 7.656 `gml_*` x86-64 → ARM, pontes Win64→AAPCS64 | **já é AArch64**, nada a traduzir |
| Runner | `libyoyo.a` de versão exata (risco de não existir) | **vem no `main`** (2024.4.0.168), coerente com o código |
| Gráfico | runner Android GLES (ok) | EGL + GLES via `eglGetProcAddress` → ganchos EGL; GL quase repassado ao Mali (o Aggelos precisou traduzir GL 4.5 → GLES) |
| Shaders | GLSL ES | GLSL ES (iguais) |
| Base pronta | nenhuma | runtime NextOS/PortCompat + `prepare.py`/`build.py` do Aggelos (jogável no RG43H) |
| Estimativa | 3–6 semanas, ~40–50% | poucas sessões até o título; chance alta (~75%) |
| Distribuição | ferramenta roda no PC do jogador | jogador extrai do próprio Switch (ExeFS + RomFS); distribuímos só o runtime |
| Versão | GOG 1.1 | Switch 1.0.3 (conteúdo pode ser um pouco anterior ao GOG) |

## Veredito
**Rota Switch escolhida; a rota do PC fica arquivada.** Mesma família do Aggelos (subsdk0 `opengl`), com menos trabalho:
GLES em vez de GL desktop, .bss pequena, áudio por audout. Riscos: RAM (texturas 868 MiB descomprimidas no pior caso +
audiogroup de 316 MB, se carregado inteiro; medir RSS no RG43H; R36S de 1 GB provavelmente não cabe), serviços novos
(ec/irs/rede/swkbd/movie) e o ritmo do runner GameMaker no A53.

Dado útil para a rota do PC, se um dia voltar: o runner do Switch é 2024.4.0.168 (o do GOG 1.1 pode ser outro; não conferido).
