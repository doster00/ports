# Estado do projeto

- Atualizado em: 02/12/2026
- Estado: **PAUSADO pelo doster00 (02/12/2026)** após a etapa (b); antes: **fase 1 em andamento** — C gerado pelo exe GOG (30.621 funções) compilou integralmente para aarch64;
  o runtime macOS ainda tem 20 bloqueios Apple e 3 headers/dependências externos. Nada rodado nem testado no console.
  Ver "Fase 1 — compilação" no fim.
- Objetivo: Resident Evil HD Remaster (2015) no RG43H por recompilação estática do `bhd.exe`.

## Base encontrada
- [NightSightProductions/RE1-Remake-Recomp](https://github.com/NightSightProductions/RE1-Remake-Recomp) (MIT), lido em 01/12/2026:
  - entrada: `bhd.exe` **Steam, Windows 32 bits**, traduzido função por função para C (~32.000 funções) com o
    [Recomp-Framework](https://github.com/NightSightProductions/Recomp-Framework) (submódulo `framework/`, commit 4a99133;
    tradutor `framework/win32/tools/recomp_w32.py`, Capstone + LIEF);
  - alvo **só macOS Apple Silicon** (macOS 14+, M1+); sem Linux/Windows;
  - sem D3D9 no runtime: renderer próprio em **Metal** (`src/render/`, `framework/win32/runtime/mtl_render.m`);
    3.152 shaders SM3 convertidos no build (dxbc-spirv → SPIR-V → SPIRV-Cross → MSL);
  - XAudio2 → CoreAudio; DirectInput/XInput → GameController; user32 → AppKit; WMV → FFmpeg; camada Steam for Mac;
  - build ~10 min, ~3 GB temporários; C gerado, exe desembrulhado e `.app` **não podem ser redistribuídos**;
  - README não informa RAM nem FPS (`tools/bench.sh`, `RT_RN_FPS=1`).

## Rota proposta (não iniciada)
Compilar o C gerado para Linux aarch64 e trocar só a camada de plataforma:

| camada | Mac | console |
|---|---|---|
| renderer | Metal | GLES 3.2 (SPIRV-Cross também gera GLSL ES) — a parte grande |
| janela | AppKit | SDL2 KMSDRM |
| áudio | CoreAudio | SDL/ALSA |
| controle | GameController | SDL GameController |
| vídeo | FFmpeg | FFmpeg |
| Steam | Steam for Mac | "sem loja" |

Precedente: o port PortMaster do Animal Well (bread) usa o mesmo Recomp-Framework com GLES 3.1
(`D:/Projetos/claude/port-knowledge/entries/recomp-estatica-pc-x86-64.md`). Machismo (bmdhacks) **não** serve: carrega
Mach-O com SDL2/bgfx/SFML, sem Metal; aqui o que interessa é o C gerado, não o app de Mac.

## Bloqueio
- **SteamStub**: o build remove o invólucro DRM do `bhd.exe` (`tools/unwrap_steamstub32.py`). Pela regra da base
  (não contornar proteção) isso para o trabalho. Saídas: cópia sem DRM (verificar se existe), ou decisão explícita
  do doster00 registrada aqui antes de qualquer build.

## Saída pelo GOG (02/12/2026)
- doster00 tem a versão **GOG 1.0 (build 85280)** em `C:/Users/usuario/Downloads/resident_evil_hd_remaster_85280`
  (5 `.bin`, ~17 GB; origem torrent → só estudo, nunca distribuir). Em 02/12 07:25 o download ainda não tinha terminado.
- O repo fixa `SHA_WRAPPED = 39b84066…429a` (Steam) e `SHA_UNWRAPPED = fc098aeb3dc6892daa128ae5608db640e18eb4f0a0620b16867351ef2b17bbf0`
  (o mesmo exe depois do `unwrap`); `patches.txt`/`native.txt` usam endereços fixos (~60 chamadas D3D9 + 2 funções nativas).
- **Resultado (02/12/2026 08:50)**, `scripts/wsl-gog-exe.sh` (innoextract 1.9, só o `bhd.exe` → WSL `~/re1-hd-gog/`):
  - sha256 GOG `eaa30a27f4e186da07eac643d29a8ada30d7e1811e7b1a08fc96fac056ed23a2` (9.936.976 bytes) ≠ `SHA_UNWRAPPED` e ≠ `SHA_WRAPPED`;
  - PE de 20/09/2018, seções `.text/.rdata/.data/.rsrc` (**sem SteamStub**), importa `steam_api.dll`, d3d9, d3dx9_43, DINPUT8,
    XINPUT1_3, WMVCore — mesmo jogo, outro build;
  - **0/98** endereços do `patches.txt` caem num `call` no exe GOG, e nenhum deslocamento constante (±256 KB) acerta 50%:
    o layout do código é outro.
- **Consequência:** a rota GOG é limpa (sem DRM), mas a recomp precisa ser **remapeada** para este exe:
  98 locais de chamada D3D9 (`patches.txt`, gerados com `tools/disasm.py` + `tools/d3dcalls.py`, que acham
  `call [reg+offset_vtable]`), 2 funções nativas (`native.txt`: sRender replay, carga de pacote de shader) e ~8 endereços
  em `src/` (`F_891100` laço de mensagens, `0x433e08/10`, `0xc853a8`, `F_7bd640`, `F_7c17d0`, `F_9dfb50`). Os offsets de
  estruturas provavelmente se mantêm (mesmo código-fonte), mas precisam de conferência. O tradutor (`recomp_w32.py`) é
  genérico e traduz qualquer exe.

## Riscos
- CPU: A53 muito abaixo do M1 (jogo leve: fundos pré-renderizados + personagens 3D).
- RAM: 2 GB no RG43H, consumo desconhecido.
- GPU: Mali-G52 2EE; texturas do PC em DXT/BC precisam de decodificação ou ASTC.

## Alternativa mais curta
- [ftp27/resident-evil-mac-decomp](https://github.com/ftp27/resident-evil-mac-decomp): decomp do RE1 PC **1997** com
  backend OpenGL e camada Linux/macOS (não é o HD).

## Estimativa (02/12/2026, sem nada compilado)
Tamanho medido no GitHub: `win32/runtime/mtl_render.m` 106 KB + `d3d9_bridge.cpp` 33 KB + `src/render/rn_*` ~70 KB
(a parte Metal a reescrever); restante do runtime (kernel32, files, ucrt, xaudio2, wmvcore, dinput) é C portável,
só `cocoa.m`/`gamepad.m`/`display.c`/`window.c` dependem de AppKit. O framework também tem `win32/dxvk.mk` (rota Vulkan).

| fase | sessões | marco de decisão |
|---|---|---|
| 1. build do tradutor no Linux/WSL + remapear 98 sites/2 nativas/~8 endereços p/ o exe GOG | 2–4 | C gerado compila |
| 2. camada Linux (SDL2 janela/controle/áudio, arquivos, WMV) | 2–3 | menu com som em x86-64 |
| 3. renderer GLES 3.x no lugar do Metal (shaders SM3 → GLSL ES pelo SPIRV-Cross) | 4–8 | primeira imagem no PC |
| 4. aarch64 no RG43H: RAM (2 GB), texturas DXT sem BC no Mali, desempenho no A53 | 3–6 | fps medido no aparelho |
| 5. polimento: saves, controles, pacote sem dados | 1–2 | |

Total 12–23 sessões ≈ 3–6 semanas no ritmo de 1 sessão/dia com testes. Maior risco: CPU do A53 (fps desconhecido até a fase 4).

### Rota genérica sem remapear (lida em 02/12/2026)
- `win32/win32.mk`: `D3D9_BACKEND ?= dxvk` (padrão). `win32/runtime/d3d9_bridge.cpp` repassa as chamadas COM d3d9 do
  guest 32 bits para **qualquer d3d9 do host com a ABI de `d3d9.h`** (hoje DXVK native → Vulkan → KosmicKrisp no Mac).
- `patches.txt` (98 `@call N_s_*`) e `native.txt` (`N_replay`, `N_pkg_load`) só servem ao renderer Metal nativo do RE1,
  que é otimização. Sem eles, o tradutor (genérico) deve aceitar o exe GOG como está.
- Para o console falta um d3d9 de host: DXVK no Mali-G52 é improvável (ver lições do RDR sobre recursos Vulkan);
  alternativas: d3d9 → GLES próprio (subconjunto usado pelo jogo, reaproveitável), Gallium Nine sobre Panfrost (troca o
  driver do sistema; conferir se o Mesa usado ainda tem Nine), ou depois portar o renderer nativo `rn_*` para GLES.
- Não vale reescrever o tradutor do zero: ele é genérico, MIT e tem testes de instruções; o que precisa ser nosso é o runtime Linux + d3d9.
- Teste barato que decide: rodar `recomp_w32.py` no `bhd.exe` GOG (sem patches) no WSL e compilar o C para x86-64/aarch64.

### Machismo (bmdhacks) — descartado (02/12/2026)
- Machismo carrega binário Mach-O arm64 **pronto, sem fonte** no Linux e troca dylibs por `.so` equivalentes
  (SDL2, bgfx→GLES, SFML, LuaJIT). README e árvore do repo: nada de Metal/AppKit/CoreAudio/GameController.
- RE HD não tem build oficial de Mac; o único Mach-O seria o `.app` gerado pela recomp (exige Mac para compilar),
  todo apoiado em frameworks Apple sem equivalente Linux. Como temos o C gerado, compilar direto para Linux aarch64 é mais curto.
- Ideias aproveitáveis: inicialização KMSDRM/EGL compartilhada com SDL; para o A53 (ARMv8.0) basta compilar com
  `-march=armv8-a` (o Machismo emula LSE/RCPC porque não recompila).

### Recompilação própria do zero — descartada (02/12/2026)
- O tradutor x86-32 → C do Recomp-Framework é genérico, MIT e testado (fuzz de instruções x87/MMX, SEH/C++ EH, CRT MSVC).
  Refazer custaria 1–3 meses só para chegar ao mesmo ponto. O que fica "nosso": runtime Linux (SDL2) + d3d9 → GLES.
- Estimativa revisada com a rota genérica: ~10–20 sessões, com primeiro marco (C gerado compila) logo na 1ª sessão.
- doster00 decidiu em 02/12/2026: só documentar, não iniciar.

## Fase 1 iniciada (02/12/2026) — tradução do exe GOG funciona
- WSL: `~/re1-hd-work/RE1-Remake-Recomp` (commit 3c53deb, framework 4a99133, submódulos dxvk/ffmpeg/spirv-cross/dxbc-spirv),
  venv `~/re1-hd-work/venv` (capstone 5.0.7, lief 1.0.0). Scripts em `scripts/wsl-*.sh` (rodar com
  `wsl.exe -d Ubuntu-26.04 -- bash /mnt/d/Projetos/ports/re1-hd/scripts/<x>.sh`).
- `scripts/wsl-gen-gog.sh`: `recomp_w32.py` no `bhd.exe` GOG (sha eaa30a27…), **sem patches/natives** → `~/re1-hd-work/gog/gen`
  (79 arquivos, 195 MB): **30.621 funções**, 247/258 imports referenciados, 1 min 39 s, 212 MB RSS. Log: `experiments/gen-gog.log`.
  Instruções não suportadas (provável dado lido como código; conferir se alguma está em código real):
  mov 19, palignr 18, pcmpistri 6, enter 4, insb 2, retf 2, out 2, aad/pop/sti/aas/arpl/pinsrb/fnsave/frstor 1.
- `scripts/wsl-cc-probe.sh`: `tables.c` (1,5 s) e `code_0000.c` (14 s, 240 MB) compilam com
  `clang --target=aarch64-linux-gnu -O2` sem erro. Os outros 77 arquivos não foram compilados.
- Runtime win32 (`framework/win32/runtime`, 485 KB): só `cocoa32.m` (23 KB) e `mtl_render.m` (106 KB) são Objective-C;
  `kernel32.c`, `misc.c`, `xaudio2_9.c` (+ `framework/runtime/*`) têm trechos `__APPLE__`/mach. Espaço do guest = janela
  de 4 GB por `mmap(MAP_NORESERVE)` em `GUEST_BASE` (`rt32.c:534`), portável (conferir com VA de 39 bits do RG43H).
  RE1 `src/render/rn_*` (~70 KB) é o renderer nativo Metal (via patches); sem ele o caminho é `d3d9_bridge.cpp` → d3d9 do host.

## Próximo passo (quando retomar)
1. **[mecânico — Sonnet ou Codex]** Compilar os 79 `gen/code_*.c` para aarch64 (4 CPUs no WSL), anotar
   erros/tempo/tamanho de `libgame.a`; depois compilar o runtime win32 para Linux (`CC=clang`, sem `.m`, sem frameworks)
   e listar cada erro por arquivo (o que é Apple-only). Não escrever camada nova ainda.
2. **[projeto — Opus]** Decidir o d3d9 do host: d3d9→GLES próprio (subconjunto que o jogo usa) vs DXVK native no Mali
   (conferir recursos Vulkan exigidos pelo DXVK desta versão contra o g29p1) e escrever a camada Linux (SDL2: janela,
   controle, áudio) no lugar de `cocoa32.m`.
3. Remapear `patches.txt`/`native.txt` só se o renderer nativo `rn_*` for o caminho escolhido.

## Fase 1 — compilação (02/12/2026)
- Script reproduzível: `scripts/wsl-phase1-compile.sh`, executado no WSL Ubuntu-26.04. Saídas de build somente em
  `~/re1-hd-work/gog/build-aarch64/`; logs em `experiments/phase1-{game,runtime}-aarch64.log` e
  `experiments/phase1-compile-summary.txt`. O primeiro lançamento do script teve um erro de nome de objeto, foi
  interrompido e seus artefatos incompletos removidos; a medição abaixo é a repetição limpa.
- `gen/` contém **77** `code_*.c` + `tables.c` = **78** fontes (não 79 como anotado antes). Com `clang --target=aarch64-linux-gnu -O2 -w -I…/win32/runtime -DRT_RELAX_FP`, máximo de 4 jobs: **78/78 limpas**, **0 erros**, 694 s;
  `libgame.a` = **48.453.658 bytes**. Isto só valida compilação, não link/execução/imagem.
- Runtime C/C++ auditado sem `.m`, frameworks Apple ou correções: **15 limpos** — `framework/runtime/{fiber,input,native,setjmp,spvfix,teb,xreverb}.c`,
  `framework/win32/runtime/{com32,crt,d3d9_shader,dinput8,imports,native32,steam32,user32}.c`.
- Runtime: **23 erros em 23 fontes**. (a) Apple: `framework/runtime/{bcrypt(CommonCrypto),boot(crt_externs),dinput(CoreGraphics),display(CoreGraphics),files(copyfile),handles(mach),kernel32(mach),pdh(mach),rt(mach),sockets(sin_len/SO_NOSIGPIPE/net/if_dl),steam(mach-o),system(clock_gettime_nsec_np/CLOCK_UPTIME_RAW/AudioToolbox),user32(CoreGraphics),wasapi(AudioToolbox),window(clock_gettime_nsec_np/CLOCK_UPTIME_RAW),xaudio2(mach)}.c`; `framework/win32/runtime/{kernel32(mach),misc(mach),rt32(MADV_FREE_REUSE/MADV_FREE_REUSABLE/mach-o),xaudio2_9(mach)}.c`. (b) header/dependência faltando: `framework/runtime/vulkan.c` (`vulkan/vulkan.h`), `framework/win32/runtime/d3d9_bridge.cpp` (`windows.h`, vindo do backend DXVK), `framework/win32/runtime/wmvcore.c` (`libavformat/avformat.h`). (c) outro: nenhum. O log contém a mensagem completa de cada um.
- Instruções não suportadas: `recomp_w32.py` grava cada uma como `bad_insn` no C (auditoria:
  `experiments/phase1-unsupported-audit.log`). Dos **61** da lista do tradutor, **50** caem em inícios fortes;
  **45 ocorrências** estão em funções com chamada direta no C gerado. As outras 11 são inícios fracos. Portanto não são
  todas dados lidos como código; não foi corrigida nem mascarada nenhuma instrução. O arquivo também registra 1 `hlt`
  adicional encontrado no C, que não entrou no contador `UNSUPPORTED` original.

## Rota gráfica (02/12/2026) — só leitura, nada compilado
Arquivos lidos copiados em `experiments/gfx-survey/` (scripts `wsl-gfx-survey{,2,3}.sh`).

**DXVK no Mali-G52 — inviável.** Submódulo = DXVK **v3.1.1** (b1a1c99). `DxvkDeviceCapabilities::checkDeviceCompatibility`
(`src/dxvk/dxvk_device_info.cpp:746`) recusa o dispositivo se faltar qualquer item marcado `true` na lista das linhas 826–1036.
Comparado com o vulkaninfo g29p1 salvo (`ports/rdr-port/docs/rdr-gpu.txt`, RG52, mesmo SoC/driver do RG43H), faltam
**15 obrigatórios**: `depthClamp`, `fillModeNonSolid`, `multiDrawIndirect`, `multiViewport`, `shaderClipDistance`,
`shaderCullDistance`, `textureCompressionBC`, `descriptorIndexing`, `runtimeDescriptorArray`,
`descriptorBindingSampledImageUpdateAfterBind`, `descriptorBindingUpdateUnusedWhilePending`, `descriptorBindingPartiallyBound`,
`robustBufferAccess2` (só `nullDescriptor` existe, e ele derruba pipelines — `entries/mali-nulldescriptor-texturesize.md`),
`VK_EXT_depth_clip_enable` (ausente). Não é ajuste de flag: descriptor indexing é a base do modelo de binding do DXVK.

**O que o jogo usa de D3D9** (`rn_d3d9_slots.h` = vtables completas do `d3d9_bridge.cpp`, 119 métodos do device; o que
importa está em `patches.txt`/`native.txt`/`rn_*`):
- o desenho **não passa por chamadas D3D9 soltas**: a função `F_7bc8a0` (replay do pacote de desenho do `sRender`) lê os
  objetos de estado da própria engine (blend, depth-stencil, raster, sampler, streams, alvos) e o RE1 a troca por `N_replay`
  (`rn_draw.c`, 357 linhas). Os 99 `@call` de `patches.txt` são criação/lock de recurso: CreateTexture/Cube/Volume,
  Create{Vertex,Index}Buffer + Lock/Unlock, CreateRenderTarget/DepthStencilSurface, Get{SurfaceLevel,CubeMapSurface},
  SetRenderTarget, GetRenderTargetData, Clear, Present, Reset, SetGammaRamp, CreateQuery/Issue/GetData, Create{Vertex,Pixel}Shader,
  CreateVertexDeclaration, CheckDeviceFormat (12×), caps/adapter;
- formatos (`rn_res.c:54`): A8R8G8B8, X8R8G8B8, R5G6B5, A1R5G5B5, A8, A2B10G10R10, L8, A8L8, L16, G16R16, A16B16G16R16,
  R16F…A32B32G32R32F, **DXT1/DXT3/DXT5/ATI1/ATI2 (BC1–5)**, D24S8/INTZ, D16/D32/DF24. Mali G52 no libmali **não tem
  S3TC/RGTC** (só Mesa tem: `graveyard-keeper/portmaster-unity/tools/mesa-kbase/README.md`) → decodificar na carga para
  RGBA8 (RAM ×4–8) ou transcodificar para ETC2/ASTC (CPU do A53; cache em disco resolve);
- alvos: até 4 cores + profundidade, viewport/scissor, cópia/StretchRect com filtro, readback; alpha test por tabela
  (`0xc853a8`); sRGB por textura; instancing; índices 16/32 bits;
- shaders: **SM1–3** em `nativePC/sa/DX9/*.arc` (3.152), convertidos por `framework/win32/tools/sm3msl/sm3msl.cpp`
  (240 linhas): dxbc-spirv (frontend sm3) → SPIR-V → `spirv_cross::CompilerMSL`. O `sm3msl.mk` **já compila
  `libspirv-cross-glsl.a`**: trocar para `CompilerGLSL` com `es=true, version=310/320` é dezenas de linhas; o modelo de
  binding fixo (`sm3msl.h`: buffers 16+k para constantes/alpha/fog/clip, textura s = sampler s) vira UBOs + `sampler2D` por registro.
  Os shaders convertidos não leem constantes int/bool (`rn_draw.c`).

**Tamanho das opções:**
| rota | o que escrever | tamanho | sessões |
|---|---|---|---|
| DXVK | — | bloqueado pelo driver | — |
| d3d9 → GLES próprio (genérico, via `d3d9_bridge.cpp`) | ~60–80 métodos reais do device + texturas/buffers/surfaces/queries/stateblocks, render states e TSS, conversão de shader em tempo de execução | 6–10 mil linhas | 8–14 |
| **`mtlr_*` em GLES (renderer nativo `rn_*`)** | reimplementar a API de `mtl_render.h` (~40 funções: tex create/upload, targets, blend/ds/raster, sampler, consts, streams/índices, draw, clear, copy, present, gamma, fence) no lugar de `mtl_render.m` (1.732 linhas, a maior parte é cache de PSO do Metal) + sm3→GLSL ES + remapear para o exe GOG | GLES ~1,5–2,5 mil linhas; remapeamento 99 sites + 2 nativas + ~8 endereços (`0xd5a048` sRender, `0xc853a8`, `0x433e08/10`, `0x887608`, `0x425632`) | 6–10 |

**Recomendação: portar o backend `mtlr_*` para GLES 3.2 e manter `rn_*` (rota 3).** A API já é de estado imediato e cabe
quase 1:1 em GL; o replay nativo pula a camada D3D9 inteira (menos CPU no A53, que é o risco principal); e o custo extra —
remapear endereços para o exe GOG — é mecânico (`tools/d3dcalls.py` acha os `call [reg+vtable]`; os ~8 endereços globais e
offsets de struct conferem-se no C gerado). Ordem: (a) sm3→GLSL ES e compilar os 3.152 shaders com `glslangValidator`
no PC (1 sessão, decide a parte dos shaders); (b) remapear patches/natives (2–3, Sonnet/Codex com a lista); (c) `gles_render.c`
com EGL/SDL2 + BC→RGBA8 primeiro, ETC2 depois (3–5); (d) RG43H. Plano B se o remapeamento emperrar: d3d9→GLES genérico
reaproveitando o mesmo `gles_render.c` como backend (as duas rotas compartilham ~60% do código).

## Runtime Linux (02/12/2026)

- Progresso parcial: referência confirmada no framework `4a9913370ee89e7d5a302ad69e4078c7ac660c56`; 20 fontes da categoria Apple copiados para `src/runtime-linux/`. O clone WSL foi usado como referência.
- `scripts/wsl-rtlinux-compile.sh` usa `clang --target=aarch64-linux-gnu -O2`, com até dois processos. O último log, `experiments/runtime-linux-aarch64.log`, não registra nenhum sucesso; suas linhas paralelas se intercalaram e o resumo `0/19` não representa uma contagem confiável dos 20 arquivos. A medição ocorreu antes da inclusão de `plat_linux.h`; é preciso corrigir o registro concorrente e recompilar.
- `plat_linux.h` contém relógio monotônico e `plat_unsupported()` com `ENOSYS`, ainda sem integração dos backends de vídeo, entrada ou áudio. As adaptações POSIX dos fontes Apple, o diff solicitado e a validação de link permanecem pendentes. Não houve teste no console.
- Atenção: `wsl-rtlinux-sync.sh` sobrescreve as cópias; não executar após modificá-las sem preservar o trabalho. As funções provisórias de identificação/nome de thread no cabeçalho também precisam de implementação correta antes de uso.

## Etapa (a) shaders GLSL ES (02/12/2026) — os 3.152 convertem e compilam
- Conversor `src/gfx/sm3gles.cpp` + `sm3gles.h` (cópia do `sm3msl.cpp` com `CompilerGLSL es=true`; compilado em
  `~/re1-hd-work/gfx/sm3gles`). Libs próprias em `~/re1-hd-work/gfx/build`: `libdxbc_spv.a` direto com clang++ (sem meson,
  77 s, -j2) e `libspirv-cross-{glsl,core}.a` (cmake/ninja, 65 s). Scripts `scripts/wsl-gfx-a-*.sh`, log `experiments/gfx-a.log`.
- Fonte: só `nativePC/sa/DX9/{Game,root,Viewer,Ending}.arc` → `~/re1-hd-work/gfx/{arc,bin}` (`arc_shaders.py`): 3.152 (274 vs, 2.878 ps).
- **ES 3.1: 3.152/3.152 convertidos (0 falha sm3→SPIR-V, 0 no SPIRV-Cross, 0 processo morto); glslangValidator ok em 3.150.**
  As 2 restantes (`ps_cdc01172`, `ps_da503089`) usam `textureLod` em `samplerCubeShadow` (`GL_EXT_texture_shadow_lod`)
  e **validam em ES 3.2**. Tempo: conversão 57 s, glslang 238 s (-P2). Saída: `~/re1-hd-work/gfx/glsl310` (75 MB, 57,8 MB de GLSL),
  tabela `glsl310/sm3_gles_shaders.inc` (3.152 linhas; formato do `sm3_shaders.inc` + flags + lista de bindings), `summary.txt`.
  Shaders gerados só no WSL (derivados dos dados do jogo).
- Ajustes necessários (todos no SPIR-V/GLSL, sem tocar no dxbc-spirv): AddressingModel PSB64→Logical; `Component 0` removido;
  `OpDemoteToHelperInvocation`→`OpKill` (discard; 0 instrução perdida); min16 → 32 bits (`min16Options`); blocos refeitos em
  **std140** (clipPlanes: planos em 16+16i; SamplerState stride 32 — o runtime empacota assim, ver `sm3gles.h`);
  sampler usado com e sem comparação (shadow dinâmico) → cópia da variável: `rn_s<s>` (binding s) + `rn_shadow<s>` (s+32),
  vertex s+16; `gl_ClipDistance` só com `RN_CLIP_DISTANCE` (o glslang recusa a extensão em ES); teste alfa em todos os 2.878 ps
  atrás de `RN_ALPHA_TEST`; UBOs vs 0–8, ps 9–17; `fixup_clipspace` ligado.
- **Riscos para a etapa (c):** todo registro de sampler vira 2 samplers GLSL → 139 shaders têm 18–20 (`GL_MAX_TEXTURE_IMAGE_UNITS`
  do libmali costuma ser 16: medir no RG43H; saída = macro por registro para tirar o caminho shadow onde não há textura de
  profundidade); binding 32+ exige `GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS` > 36; ~18 KB de GLSL por shader (caminhos dinâmicos
  dref/gather/proj) → compilar sob demanda e guardar `glProgramBinary` em disco; clipagem do usuário desligada.
- Próxima sessão: etapa (b) remapear `patches.txt`/`native.txt` para o exe GOG (mecânico → Sonnet ou Codex, sessão nova);
  a etapa (c) usa `sm3gles.h` como contrato de binding.

## Etapa (b) remapeamento Steam → GOG (02/12/2026) — feito, sem teste de execução
- Saídas em `experiments/remap/`: `patches-gog.txt`, `native-gog.txt`, `tabela-steam-gog.md` (cada linha com bytes e evidência),
  `globais-gog.md`. Ferramentas em `tools/remap/` (`gogcalls.py`, `match1-4.py`, `final.py`, `srender.py`, `cmptabs.py`) e
  `scripts/wsl-remap-{1,2,3,4,6,7}.sh`; trabalho em `~/re1-hd-work/remap/` (leitura apenas do `gen/` e do exe; `build-aarch64` intocado).
- Método: o exe Steam desembrulhado não existe aqui, então o casamento é pelo **GOG**: todas as 12.389 chamadas `call [reg+vtable]`
  por função (`gen/*.c`) × a sequência de offsets de vtable que cada função Steam do `patches.txt` exige (nomes via `rn_d3d9_slots.h`),
  ordem e distância relativa dentro da função, deslocamento entre builds (varia de −0x56e90 a −0x1a0a0, monótono) e, nos casos sem
  vtable, o código vizinho (thunks `jmp [d3d9]`, `SteamAPI_RunCallbacks`, `test dl,7`).
- **Resultado dos 99 sites** (98 `@call` + o `;` do filtro de modos): **96 achados, 3 ambíguos, 0 faltando**.
  Ambíguos: `9de5d3`/`9de633` (dois destrutores gêmeos `F_9c34c0`/`F_9c3510`, mesma nativa `N_s_release`, ordem só inferida) e
  `a059fd` (`Release` +0xd de `F_9ebd40`; o Steam a põe entre CreateVB e Unlock, o GOG entre CreateIB e Unlock — provável ICF).
  Exatidão extra: as sequências de offsets são idênticas em `F_9c3850` (10 sites), `F_9c4780`, `F_763520` (12 CheckDeviceFormat com o mesmo
  intervalo `0x21e` entre o 4º MSAA e o 1º CheckFormat do bloco final) e `F_766910` (5 de 5 a ±1 byte).
- **Extras**: o GOG tem 2 criações sem par patchado no Steam (`9eb963` CreateVB, `9ebcba` CreateIB, funções "construtor"); entraram
  no fim do `patches-gog.txt` como preventivo. Há também 4 `CheckDeviceMultiSampleType` e vários `Release`/`Unlock` que o Steam também
  deixou sem patch; o trap do runtime (`RT_RN_STRICT=1`) lista o que faltar.
- **Nativas**: `N_replay` → `F_765ac0` (Steam `7bc8a0`), `N_pkg_load` → `F_b59af0` (Steam `b77d30`), ambos achados.
- **Globais**: `sRender::mpInstance` `0xd5a048` → **`0xde4a90`**; tabela de alpha func `0xc853a8` → **`0xcd7238`**; `0x433e08/10` são
  offsets de struct e **não mudam**; `0x887608` e `0x425632` não são endereços (pedaços de `0x8876086A` e do FOURCC `R2VB`).
- Não conferido (etapa c): sRender `+0x31`, campos de pacote/estado lidos em `rn_draw.c`, e `this+0x72` (contagem de programas do pacote).
- **Limite**: nada foi aplicado nem executado; `patches-gog.txt` precisa de um teste do tradutor (`recomp_w32.py --patches`) e do
  `RT_RN_STRICT=1` quando o runtime rodar. Sem o Steam exe, a prova é estrutural, não byte a byte.

### Próxima sessão
- **Modelo:** Opus para a etapa (c) (`gles_render.c`, API `mtlr_*` → GLES 3.2); Sonnet/Codex só para a parte mecânica (regenerar o C
  com `patches-gog.txt`/`native-gog.txt` e recompilar `gen/` — ~12 min com -j2).
- **Sessão nova:** sim; o estado todo está neste arquivo e em `experiments/remap/`.
- **Prompt:** "Port RE HD Remaster — etapa (c) do STATUS.md em D:/Projetos/ports/re1-hd: leia AGENTS.md do hub e as seções
  'Rota gráfica', 'Etapa (a)' e 'Etapa (b)'. Regenere o C do GOG com experiments/remap/patches-gog.txt e native-gog.txt, confira os
  offsets 'não conferidos', e comece `gles_render.c` (EGL/SDL2, BC→RGBA8, sm3gles.h como contrato de binding). Não toque em build-aarch64
  sem cópia; WSL só em scripts/*.sh com LF, -j2."

## PAUSADO (02/12/2026)
- Pausa pedida pelo doster00 depois da etapa (b). Nada a desfazer: só leitura/cópias em `~/re1-hd-work/remap/`; `build-aarch64` intocado; console não usado.
- Estimativa registrada para a primeira imagem no RG43H: **7–13 sessões** (regenerar/recompilar 0,5; runtime Linux 2–3; link e boot 1–3;
  `gles_render.c` 3–5; teste no aparelho 1–2). Riscos: RAM (guest 4 GB), CPU do A53 (alvo ≤30 fps), limite de samplers (shaders com 18–20).
- Opção barata ao retomar: teste mínimo EGL + shaders no RG43H (1–2 sessões) para medir o limite de samplers do libmali antes de investir no resto.
- Retomar: ler "Etapa (b)" e o bloco "Próxima sessão" acima; pedir o jogo de novo só se o GOG sumir de `~/re1-hd-gog`.
