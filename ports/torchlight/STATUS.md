# Estado do projeto

- Atualizado em: 15/12/2026
- Objetivo: Torchlight 1 (XBLA 1.0.140.0) jogável no RG43H (Mali-G52, 2 GB). Dados do usuário; nada do jogo distribuído.
- Fontes GPL3 avaliadas:
  - A) `liartes/torchlight-nx` @ 40e40c5 (18/11), clone no WSL em `~/work/torchlight-nx`. O renderizador Vulkan nativo (`src/natif`) existe **só na build
    Switch** (SDK do NFSMW-NX + NVK/mesa-switch). A build PC (`run.sh`, CMake com só `main.cpp` + instalação) usa o ReXGlue 0.10.0 de estoque com
    `--gpu_plugin=xenos` = GPU emulada do Xenia em Vulkan. O SDK 0.10.0 tem pacote `linux-arm64` publicado (o download no WSL falhou; não refeito).
  - B) `YaPeL/torchlight-recomp` (main, 21/11): port PC nativo ReXGlue (SDK + `patches/series`) + **OGRE 14.6**; GL 3.3 no Linux, D3D11 no Windows,
    **GLES 3 no Android arm64** (render system GLES2 do OGRE + RTSS GLSL ES; DXT convertido para ASTC/ETC2 na instalação, porque Mali não tem BCn).
    Vulkan só pelo fallback Xenos (`--native_live=off`), com device loss documentado (`docs/vulkan-device-loss.md`).
- **Decisão (15/12): rota B.** Não depende de Vulkan (GLES 3.2 do libmali basta), já roda em arm64 (Android, macOS) e já resolve a falta de BCn no Mali.
  A rota A exigiria portar o renderizador Switch (Horizon/NVK) ou depender do Xenos em Vulkan, que pede muito mais que o G52 oferece.
- Próximo passo: ler `docs/BUILDING.md` e `docs/android-port.md` do repo B; compilar de forma cruzada para aarch64 no WSL o SDK com patches (`tools/deps/build_sdk.sh`)
  e o OGRE 14.6 (GLES2 + EGL/SDL3 em KMS/DRM, sem Android); codegen com o `default.xex` do usuário; ligar o jogo com `linux-arm64`.
  Riscos: OGRE com EGL sem X11/Wayland no dArkOS (SDL3 kmsdrm), RAM de 2 GB, CPU A53.
- **15/12 (build cruzada, rota B)** — repo `~/work/torchlight-recomp` @ a59adaa. Scripts em `scripts/`:
  - `mk-sysroot.sh`: sysroot Debian trixie arm64 (`~/work/sysroot-trixie-arm64`, mmdebstrap extract; precisa criar os links `lib/bin/sbin`).
    Toolchain CMake: `scripts/aarch64-trixie.toolchain.cmake` (clang 21 + lld).
  - `build-ogre-arm64.sh`: OGRE 14.6 estática, GLES2/EGL (alvo `linux-gles` do `build_ogre.sh`) → `~/ogre14-arm64` **OK**.
  - kmsdrm (sem X11/Wayland): `src/patches/rexglue-tl1-kmsdrm.patch` (SDL3 com KMSDRM+GLES; janela GL ES 3.2 no kmsdrm),
    `ogre-tl1-kmsdrm-current-context.patch` (`TL1_EGL_KMSDRM=1`: EGLWindow adota o contexto corrente do SDL; troca por
    `SDL_GL_SwapWindow`), `torchlight-tl1-kmsdrm.patch` (`NativeWindow::kKmsdrm` em `platform_linux.cpp`). Compilam; não testados.
  - `chain-sdk.sh`: SDK do PC (ferramenta do codegen) + mesmo ajuste kmsdrm (o codegen_id tem de bater) + SDK arm64 (`build-sdk-arm64.sh`).
  - `build-game-arm64.sh`: codegen com `default.xex` (sha256 87e4e1cd…, cópia em `~/work/360tools/extracted/extracted/`) + preset `linux-arm64-release`.
- **15/12: compilou.** SDK PC + SDK arm64 + codegen + jogo `linux-arm64-release` OK (`chain-sdk.sh`, log `~/work/tl1-chain.log`).
  Instalação relocável em `~/work/tl1-install` (112 MB, `bin/torchlight` aarch64, `lib/librexruntime.so`, `bin/ogre/`), glibc máx. 2.38.
  NEEDED inclui libX11/X11-xcb/Xext/Xrandr/xcb/wayland-client/EGL: conferir no RG43H ou levar as do sysroot.
  Pacotes instalados no WSL (root): lista do `ubuntu_toolchain.sh` (+ libxtst-dev); sysroot recebeu os mesmos em arm64.
- **15/12 tarde: RODA no RG43H (<ip-do-console>).** Teste `dist/test/run-test.sh 60` (ES parado, `SDL_VIDEO_DRIVER=kmsdrm TL1_EGL_KMSDRM=1`,
  `--game_data_root /roms/ports/torchlight1/game --user_data_root .../data`). Captura kmsgrab 1024x768 aos 55 s: **menu principal com
  imagem correta** (logo, cenário 3D, cão, botões), textos em russo (ajustar idioma em Opções), tela "Начать" (Start).
  Aos 15 s ainda tela do console (carregando). RSS 597 MB (15 s) → 778 MB (55 s). Encerra por TERM em 2 s.
  Avisos RTSS: "Two or more active samplers of different type are assigned to the same texture unit" (a investigar).
  Correções no caminho: kmsdrm do SDL caía dentro de um `else()` do patch sdl-software-renderer; OGRE `start()` lia extensões sem display.
- Validação: imagem do menu por captura. Falta: confirmação do usuário, controle, som, fps, entrar em jogo, idioma, launcher do ES.
- Próximo: launcher no ES (gptokeyb não deve ser preciso: SDL lê o gamepad), usuário testar menu/controle/som; idioma; medir fps em jogo e RAM.
- Dados do jogo: pacote instalado em `<pasta-do-jogo>` (nunca distribuir).

- 15/12/2026: lançador `dist/Torchlight.sh` instalado em /roms/ports/Torchlight.sh (log em /roms/ports/torchlight1/log.txt). Falta teste físico: controle, som, idioma.
- 15/12/2026 (2): lançador abre por cima do ES (parar o ES matava o lançador). Russo vinha de game/translations/TRANSLATION.DAT.adm (renomeado .ru-orig → inglês). Teclado: SDK xam_ui.cpp responde XamShowKeyboardUI com TL1_KEYBOARD_TEXT (lançador: Hero). Select+Start: exitwatch.py (jogo roda como root). Nada disso testado ainda.
- 15/12/2026 (3): usuário confirmou: Select+Start fecha (exitwatch); campo do nome preenche "Hero" sozinho (TL1_KEYBOARD_TEXT). Russo está no pak.zip (184 .adm com cirílico) → precisa do pacote XBLA original p/ inglês.
- 15/12/2026 (4): pacote XBLA "World" (Vimm, sha256 c137f01f…) extraído com scripts/stfs_extract.py (57 arquivos, xex = 87e4e1cd… igual ao da build; pak.zip 8ffc7024…, sem textos russos). Instalado em game/; russo guardado em game.ru-orig/. Falta usuário confirmar inglês.
- 15/12/2026 (5): teclado na tela (grade ImGui no KeyboardInputDialog do SDK, sdk_kmsdrm_edit.py "TL1 OSK") instalado; lançador sem TL1_KEYBOARD_TEXT (comentado). Anterior em build/*.pre-osk. Não testado.
- 15/12/2026 (6): usuário confirmou teclado na tela ótimo. A/B e X/Y invertidos → lançador define SDL_GAMECONTROLLERCONFIG (a:b0,b:b1,x:b3,y:b2; sistema tem a:b1,b:b0,x:b2,y:b3). Não testado.
- (6b) o SDL usava o mapa embutido a:b0,b:b1,x:b2,y:b3 (não o de /opt/inttools); lançador corrigido p/ a:b1,b:b0,x:b3,y:b2. Ver linha "SDL Controller 0" no log.
- 15/12/2026 (8): **no RG52 a imagem sai de pé (vertical)** — painel retrato 720x1280 e nossa rota (SDL3 kmsdrm + EGL próprio do OGRE) não gira. Pendente: launcher detectar retrato e aplicar rg52rot.so (cópia do NSMBW) ou giro no patch EGL do OGRE. Ver port-knowledge/entries/rg52mini-sdl3-kmsdrm-rotation.md.
- 15/12/2026 (7): usuário confirmou botões A/B/X/Y certos. Jogável no RG43H: imagem, controle, Select+Start, teclado na tela, inglês. Falta: som, fps em fase, zip distribuível.
- 15/12/2026 (9): **giro p/ painel retrato** dentro da OGRE (`scripts/ogre_rot_edit.py`, patches `src/patches/ogre-tl1-rotate-glesw.patch` + GLSupport): com `TL1_ROTATE=90|270`
  o glesw troca o "framebuffer 0" por um FBO paisagem e `tl1rot_present()` desenha girado antes do `SDL_GL_SwapWindow`. O rg52rot.so NÃO serve aqui (SDL3 está em
  librexruntime.so e importa DRM direto; o shim só embrulha `dlsym` do executável). Lançador: DSI 720x1280 sem tela externa → `TL1_ROTATE=270` (`port.env` TL1_ROTATE=0/90).
  Binário b2e9bc24… (anterior 92dbfe48… em `~/work/tl1-install.before-rot` e `build/bin/torchlight.before-rot` no RG43H <ip-do-console>).
  RG43H: sem giro, menu normal por captura (`captures/rot/rot-a2/shot-55.png`). Forçado (`TL1_ROTATE_FORCE=1`): imagem girada, mas **o jogo desenha só na área do
  tamanho da janela SDL** (1024x768 dentro do FBO 768x1024 → cortada, `captures/rot/rot-b`). No RG52 deve sair girada e cortada → **RG52 NÃO TESTADO, provável corte**.
  Próximo: achar onde o backend lê o tamanho da janela SDL (viewport/câmera) e usar o da OGRE quando `tl1rot_active()`; validar com TL1_ROTATE_FORCE no RG43H.
  Patch p/ grupo: `dist/patch-rot` → zip na Área de Trabalho (Torchlight.sh + build/bin/torchlight).
  Lição de build: `cmake --install` da OGRE regrava os cabeçalhos com data nova e recompila todo o código gerado (~40 min); p/ mudar só .c/.cpp da OGRE, copie só as libs .a e religue.
- 16/12/2026 (10): usuário no RG52 com o patch v1: girado e no sentido certo, mas só ~720x405 no canto (o jogo usava o tamanho da janela SDL 720x1280).
  Correção `scripts/game_rot_edit.py` (patch `src/patches/torchlight-tl1-rotate.patch`): FindGameWindow e OnWindowPixelSizeChanged trocam w/h com TL1_ROTATE.
  Binário 3e87c131…: RG43H normal igual (`captures/rot/rot-c`), forçado mostra menu inteiro girado (`rot-d`). Zip v2 na Área de Trabalho. Falta usuário ver no RG52.
  (Mexer em torchlight_app.h também recompila o código gerado; próxima vez prefira .cpp.)
- 23/12/2026 (11): **R36S (<ip-do-console>) fechava na hora** pelo menu. log.txt (21/12): `symbol lookup error: librexruntime.so: undefined symbol: gbm_bo_get_modifier`.
  A libgbm do R36S é a libmali G31 r13 "gbm" (24 `gbm_*`): faltam `gbm_bo_get_modifier/plane_count/handle_for_plane/stride_for_plane/offset` e
  `eglGetPlatformDisplay` (`ldd -r`: 6 indefinidos). Shim `src/compat/tl1gbmcompat.c` (plano único, MOD_INVALID, EGL→EXT; build `scripts/build-gbmcompat.sh`,
  sha256 3b661d6e…) em `build/lib/`; com LD_PRELOAD o `ldd -r` fica limpo. Lançador: preload só se a libgbm não tem `gbm_bo_get_modifier`
  (RG43H/RG52 inalterados); grava `LD_PRELOAD=` no log. Anterior: `dist/Torchlight.sh.before-gbmcompat` e `/roms/ports/torchlight1/Torchlight.sh.before-gbmcompat`.
  **Jogo NÃO rodado no R36S ainda** (só ligação conferida). Riscos seguintes: RAM (RG43H ~780 MB RSS no menu; R36S 895 MB + zram 512 MB, ES aberto por baixo),
  SDL_GAMECONTROLLERCONFIG tem GUID do rk3562 (no R36S é ignorado → A/B podem sair trocados), CPU A35. Lição: `port-knowledge/entries/libmali-old-gbm-modifier-shim.md`.
- 23/12/2026 (12): **abriu no R36S pelo menu** (usuário: entrou com Continue; "engasgos, não parece 30 fps"). Medição com o jogo vivo (~2–4 min, só leitura):
  RSS 500 MB + 330 MB no zram (pico VmHWM 774 MB); zram 512 MB **cheio** (SwapFree 0); MemAvailable ~100 MB, free ~10 MB.
  Peças: memória do guest `/dev/shm/xenia_memory_*` 253–275 MB residente; GPU (mali0 gpu_memory) ~150 MB; anon do host 144 MB residente (região de 256 MB quase toda no zram).
  `vmstat 1`: si/so ~0, mas **bi 2–43 MB/s contínuo** e wa até 15 % = página de código/dados sendo descartada e relida do cartão → engasgos prováveis.
  Threads: `Main XThread` 85 % de um núcleo, `tl backend` 54 %; GPU load 40 % a 400 MHz (GPU não é o gargalo). Clocks: CPU 1008 MHz (máx. 1368), GPU min=max=400 (máx. 600),
  temperatura 76 °C com power_allocator; lançado por `sudo perfmax performance` do ES. ES ocupa só 3 MB residentes (25 MB c/ swap). q/s NÃO medido (sem contador).
- 23/12/2026 (13): Select+Start não fechava no R36S: GO-Super Gamepad não tem BTN_SELECT/START (704/705 = TRIGGER_HAPPY1/2). `tools/device/exitwatch.py` aceita os dois pares
  (anterior `.before-r36s`); cópia em dist/ e no cartão; vigia `event2`. Falta usuário confirmar. Jogo fechado por TERM via SSH a pedido (2 s).
  Próximo (um por vez): (a) contador de quadros/tempo por quadro; (b) zram maior só durante o jogo (restaurar na saída) e medir `bi`/engasgos; (c) teto de clock vs térmico;
  (d) cortar textura (GPU 150 MB) se ainda faltar RAM.
