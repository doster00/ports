# Fase 5 — integração: jogo inteiro linux-arm64 (GLES + plataforma Linux + som), validado sob qemu — 21–22/12/2026

- Objetivo observável: binário único do jogo para o R36S (`linux-arm64`, host d3d9 GLES 3.2, plataforma Linux
  handheld, som do jogo) chegando à abertura/título sob `qemu-aarch64` com Mesa arm64 em contexto **OpenGL ES 3.2**,
  todos os shaders reais compilando em GLSL ES; pacote montado sem dados do jogo.
- Console: **nenhum** (acesso ao R36S ainda bloqueado). Tudo abaixo é WSL Ubuntu-26.04 + qemu-aarch64 10.2.1 +
  Mesa 25.0.7 llvmpipe do sysroot trixie arm64 (não é Mali).
- Separação da evidência: **compilou** (build) / **rodou sob qemu** (log, quadros apresentados) / **imagem vista**
  (PPM do próprio programa convertido e olhado). Nada rodou no aparelho; som não foi ouvido (saída desligada).

## Commits (branch `linux-platform`, clone LF `~/work/psychonauts-nx` → trazidos para `upstream/wt-linux`, sem push)

| Commit | O quê |
|---|---|
| `c1962f7` | clang: `validate_sh2_calls.compile_group` não tenta digerir `cc1` inexistente (clang responde só o nome a `-print-prog-name=cc1` → `FileNotFoundError: .../cc1`); `fast_functions/recomp_types.h`: `shufps`/`unpcklps` por faixas sob `__clang__` (clang não tem `__builtin_shuffle` com máscara variável; 2.299 funções do som falhavam). |
| `ae74dfb` | **C do alvo compilado pelo GCC cruzado** (`tools/linux/a64cc`: `aarch64-linux-gnu-gcc` 15 com `-nostdinc` + includes do sysroot trixie; link clang+lld). Padrão do alvo; `PSY_LINUX_CC=clang` volta ao clang. `build_game.py` grava o binário 0755. |
| `fc53d0f` | Plataforma: `PSYNX_SDL_VIDEODRIVER` (x11/wayland), `PSYNX_WINDOW_SIZE=WxH` (janela, não tela cheia, no papel do painel), `PSYCHONAUTS_WINDOW_HIDDEN`. Sem elas nada muda (modo do painel, tela cheia, driver que o SDL escolher = KMSDRM no console). |
| `a5a9851` | `tools/linux/add_profile_slots.py`: slots `Profiles/Profile 1..3` na captura e em `game/` (achado 5). |

Config do checkout em D: (`core.autocrlf=true`) **não** foi alterada; no D: o `tools/linux/a64cc` sai com CRLF (modo 100755
no índice) — só o clone LF do WSL é usado para compilar.

## Achados

1. **Jogo compilado por clang para no CRT (`exit 97`)**: com tudo em clang 21 (decisão da fase 4) o programa sai
   97 em 0,3 s, dentro de `auto_006ed1d6` (`_onexit` do CRT), na checagem de `psychonauts_cpp_epilog_call`
   (`tools/contracts/cpp_startup_contract.py`): `MEM32(fs:[0]) != ebp-16` no epílogo SEH. Achado com `gdb-multiarch`
   no stub do qemu (`scripts/f5-gdb.sh`: `break exit`, desmontagem a partir do LR). O mesmo código com
   `aarch64-linux-gnu-gcc` 15 (o compilador com que o upstream valida desktop/Switch) passa. Causa exata no clang
   não isolada (provável diferença de ordem de avaliação/semântica em macros do código traduzido); decisão: GCC
   para o C, clang só para link e C++ (tradutor de shaders). Glibc continua no teto **2.38** (cabeçalhos do trixie).
2. **qemu sai 1 calado sem bit +x**: `shutil.copyfile` do `build_game.py` deixava o binário 0644; `qemu-aarch64`
   termina com 1 sem mensagem (nem `-strace` mostra nada). Corrigido (0755). No aparelho o lançador já faz chmod/ld.so.
3. **`userdata/` pré-criada vazia é recusada** (stop em `cpp_userdata_root`, por desenho: pasta sem `.nx-owner`
   nunca é adotada). O pacote não deve trazer `userdata/` (não traz); o programa cria com o marcador no 1.º uso.
5. **Criar o 1.º perfil parava** (`f5-newgame-2`, v2): no Enter do "Pick Nickname: Raz", stop em
   `cpp_open_userdata` ao abrir para escrita `C:\Psychonauts\Profiles\Profile 1\Profile 1- Raz`. O jogo grava em
   `Profiles\Profile N\` mas nunca cria as pastas (sem tratamento de `CreateDirectoryA` no host; o upstream supõe
   uma pasta de PC que já jogou ou com Steam Cloud, cuja captura tem `profiles/profile 1..3`). A pasta Steam do
   usuário não tem `Profiles`, e a captura (embutida no binário) também não. Correção (`a5a9851`):
   `tools/linux/add_profile_slots.py` acrescenta as 3 pastas vazias à captura e a `game/` (originais guardados em
   `build/fixtures/phase25/*.orig`), e o lançador cria as que faltarem em `gamedata/` (sem duplicar grafia).
   Rebuild v3 em 167 s.
4. Busca de arquivo sem caixa já existe (`cpp_ci_component`): `Psychonautsdata2.pkg` da Steam abre no ext4.

## Binários

| Build | sha256 | Bytes | Observação |
|---|---|---|---|
| `build/linux/v1/psychonauts.aarch64` (clang) | `42979f2e…a2680` | 29 509 376 | **descartado** (exit 97 no CRT) |
| `build/linux/v2/psychonauts.aarch64` (GCC+lld) | `ae172b1c1d42f21e878975ff8b45555633de69e846a9a3b55863d69a86f85791` | 29 710 512 | substituído pelo v3 (para ao criar perfil) |
| `build/linux/v3/psychonauts.aarch64` (GCC+lld + slots de perfil) | `6a0e4c03c380217b11de1abc4a8dd50e2b8de35827796145a8c1c5d044441975` | 29 714 512 | **o do pacote** |

v2: ELF aarch64 PIE, `-march=armv8-a+crc -mtune=cortex-a35`, checagem de ABI "stack pointer only", com som
(`--sound build/game-code/sound-dlls/linux`, isactwin + AudioDrv traduzidos, 0 falhas), não "stripado".
**GLIBC máx 2.38, GLIBCXX máx 3.4.21**, RUNPATH `$ORIGIN/libs`. NEEDED: libm, libSDL2-2.0.so.0,
libavformat.so.61, libavcodec.so.61, libavutil.so.59, libstdc++.so.6, libopenal.so.1, libvorbisfile.so.3,
libvorbis.so.0, libogg.so.0, libgcc_s.so.1, libc.so.6, ld-linux-aarch64.so.1.
Tempos: som 6 min; jogo 644 s (regenerate linux-arm64 reaproveita a tradução; só recompila 185 unidades).

## Validação sob qemu (`scripts/f5-run.sh SAIDA SEG CENARIO [VAR=v]`)

Ambiente: `PSYNX_SDL_VIDEODRIVER=x11 PSYNX_WINDOW_SIZE=640x480 PSYCHONAUTS_WINDOW_HIDDEN=1 PSYNX_NO_AFFINITY=1
PSYNX_REAL_CLOCK=0` (relógio virtual, para os roteiros por quadro dos cenários) `PSYNX_SHADER_CHECK=1
PSYNX_SOUND_OUTPUT=0`, Mesa do sysroot, entrada de `manifests/scenarios/<cenário>.json`. Logs do programa em
`build/runs/<saída>/logs/`.

| Execução | Resultado | Evidência |
|---|---|---|
| `f5-title-2` (title, RGBA8, 200 s) | **rodou**: contexto `OpenGL ES 3.2 Mesa 25.0.7 … llvmpipe (ES 3.2)`; **514 shaders compilados** (GLSL ES 3.10), **101 programas ligados**, 0 falhas de compilação/ligação; 1.100 quadros; saiu pelo tempo-limite com SIGTERM tratado (reason 13 = sair no present, "program returned 0 (ended by a signal)"). RSS máx do qemu 1,29 GB. | **imagem vista**: `captures/fase5/f5-title-2-250.png` (logo Double Fine = vídeo Bink via FFmpeg), `-1000.png` **igual** a `captures/fase2/a64-title-1-1000.png` (GL desktop) |
| `f5-dxt16` (title, `PSYCH_DXT_FMT=16`, 200 s) | **rodou**: `DXT textures decoded to 16-bit RGB5_A1/RGBA4`; mesmos 514/101; 1.500 quadros; RSS máx 759 MB | **imagem vista**: `f5-dxt16-1000.png` igual ao RGBA8; `-1500.png` (abertura, cérebro projetado) sem faixas visíveis |
| `f5-newgame-1` (newgame, `PSYNX_MENU_CURSOR=0`, encerrado por mim com SIGTERM aos 2.703 s) | **rodou** 13.911 quadros sem stop: menu do cérebro (↑, ←, Espaço) → novo jogo → cutscenes da abertura → tela de perfil; saída limpa pelo SIGTERM. Cena do beliche a ~1,2 q/s sob qemu+llvmpipe emulado (render thread 220–280 ms/quadro esperando desenho; não representa o Mali). RSS (log do programa = processo qemu) 728 MiB; `time -v` 778 MB. O roteiro só aperta Espaço no quadro 16.500 (não cabia). | **imagem vista**: `f5-newgame-1-3000.png` (crianças, abertura), `-12000.png` (Oleander, Milla e Sasha no acampamento), `-13000.png` = **"CREATE A PROFILE"** no beliche, igual a `fase2/title-2-15300.png` |
| `f5-newgame-2` (v2; roteiro antecipado: Espaço 13.100, Enter 13.600, X 16.600) | **rodou** até o quadro 13.601 e **parou** ao criar o perfil (achado 5) | **imagem vista**: `f5-newgame-2-13500.png` = "Pick Nickname: Raz" |
| `f5-newgame-3` (**v3**, mesmo roteiro, encerrado por mim com SIGTERM aos 4.703 s) | **rodou** 15.000+ quadros sem stop: perfil criado (`userdata/Profiles/Profile 1/Profile 1- Raz` + `.ini`, escrita segura pelo overlay), carga, **primeiro tutorial jogável**; o movimento de mouse injetado (14.600+) fez o tutorial avançar de "look right" para "look up" (entrada aceita). Saída limpa pelo SIGTERM. RSS máx **765 MiB** (log do programa) / 816 MB (`time -v`) com RGBA8. No tutorial: 2,4 s por quadro sob qemu (render thread 2,2 s = llvmpipe emulado; thread do jogo 195 ms de CPU emulada). | **imagem vista**: `f5-newgame-3-14000.png` (preto, transição), `-14500.png` "Move [mouse] to look right" (Raz e Oleander na névoa), `-15000.png` "Move [mouse] to look up" |

Recusas do verificador de shaders: só **variantes "cubo"** forçadas pelo `PSYNX_SHADER_CHECK` em 3 pixel shaders
`ps_1_1` (495: `texm3x2tex`; 509 e 510: `texbem`) — "shader variant translation: … with a cube texture". São
combinações que o D3D9 não admite (texbem/texm3x2tex amostram 2D); a recusa é do tradutor (comum ao desktop), não
do GLES. Os 514 shaders base compilam. Nada a corrigir no host GLES nesta fase.

RSS: medido no processo `qemu-aarch64` inteiro (`/usr/bin/time -v`: inclui cache JIT do qemu, llvmpipe e páginas
tocadas da janela de 4 GiB) → só ordem de grandeza; a diferença RGBA8 × 16 bits (1,29 GB × 0,76 GB) mistura o
formato das texturas com o cache de shaders do Mesa (2.ª execução compilou em 1,9 s contra 24 s). **Medir no R36S.**

## Pacote

`D:/Projetos/ports/psychonauts/package/`: `Psychonauts.sh` (lançador da fase 4 + criação dos slots
`gamedata/Profiles/Profile 1..3` quando faltam; `bash -n` ok, LF) + `psychonauts/psychonauts.aarch64` (**v3**,
sha256 `6a0e4c03c380217b11de1abc4a8dd50e2b8de35827796145a8c1c5d044441975`, 29 714 512 bytes; mesmas NEEDED/GLIBC
do v2) + `SHA256SUMS` + `README-LEIAME.txt` (nota: não criar `userdata/` à mão) + `gamedata/COLOQUE-O-JOGO-AQUI.txt`.
O binário carrega a captura da pasta Steam deste usuário (build 5757472) + os slots; outra cópia (GOG, outra
versão) precisaria de captura própria.
**Nenhum dado do jogo.** Sem `libs/` por ora.

Candidatos a `libs/` (decidir após `ld.so --list` no R36S): `libopenal.so.1` (1,4 MiB), `libvorbisfile.so.3`,
`libvorbis.so.0`, `libogg.so.0` (≈0,3 MiB juntos). **FFmpeg 7 do Debian não serve para `libs/`**: `libav*.so.61`
arrastam 149 bibliotecas / 127 MiB (x265, aom, codec2, rsvg, gnutls…; `scripts/f5-libdeps.py`). Se o dArkOS não
tiver `libavformat.so.61`, compilar uma FFmpeg mínima (só demuxer+decoders Bink, sem dependências) ou estática.
SDL2: usar a do sistema (KMSDRM + libmali); a do sysroot puxa X11/Wayland/pulse.

## Scripts (LF, `scripts/`)

`f5-fetch.sh` (traz o branch ao clone), `f5-profiles.sh` (slots de perfil na captura, guarda `.orig`),
`f5-build.sh NOME` (som + jogo), `f5-summary.sh RUN`, `f5-run.sh`, `f5-frames.sh RUN [Q…]`
(PNG em `captures/fase5`), `f5-gdb.sh` (backtrace no `exit` sob `qemu -g`), `f5-a2l.sh BIN SIM DESLOC`
("stopped from host code at X+N" → função), `f5-libdeps.py`, `f5-commit.sh`, `f5-clangprobe.sh`.

## Pendências para o 1.º teste no R36S

1. Acesso SSH (senha/chave) e levantamento só-leitura: `ld.so --list` do binário (faltam `libav*.so.61`?
   `libopenal.so.1`? `libvorbis*`?), SDL2 com KMSDRM, `overcommit_memory`, RAM livre com o ES parado.
2. Copiar o pacote para `/roms/ports/` e o jogo (5,2 GB, a mesma cópia Steam) para `ports/psychonauts/gamedata/`
   (tar+zstd, `port-knowledge/entries/tar-zstd-transfer.md`).
3. Se faltar FFmpeg 61: FFmpeg mínima (Bink) em `libs/`, não a do Debian. OpenAL/Vorbis do sysroot servem em `libs/`.
4. Medir no aparelho: RSS + memória da GPU com RGBA8 e com `PSYCH_DXT_FMT=16`; tempo por quadro (thread do jogo ×
   render); temperatura. Compilação dos 514 shaders pelo compilador do Mali (`PSYNX_SHADER_CHECK=1`).
5. Comando do teste (com tempo-limite e ES restaurado pelo próprio console; volume intocado pelo lançador):
   ```
   ssh ark@IP 'touch /roms/ports/psychonauts/conf/capture-frames; sudo systemd-run --unit=psy-test --collect \
     -p RuntimeMaxSec=300 -p KillSignal=SIGTERM -p TimeoutStopSec=20 \
     -p "ExecStopPost=+/bin/systemctl start emulationstation" --uid=ark --gid=ark \
     -E PSY_DETACHED=1 -E HOME=/home/ark -E PSYNX_SHADER_CHECK=1 /bin/bash /roms/ports/Psychonauts.sh'
   ```
   Depois: `systemctl is-active emulationstation`, `logs/launcher.log`, `logs/psychonauts.log`, `logs/stage.txt`,
   `logs/frames/*.ppm` (→ `scripts/ppm2png.py`). Segunda rodada igual com `-E PSYCH_DXT_FMT=16`.
