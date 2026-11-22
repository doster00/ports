# Sea of Stars no RG52 Mini (dArkOS) — estado do port e passagem

Documento de passagem: o que foi feito, como, por quê, o que já foi descartado e o que falta.
Leia inteiro antes de mexer. Sessão 1: 16/11/2026. Sessão 2: 16–17/11/2026 (desempenho pelo URP, menu de opções).
Sessão 3: 17/11/2026 (UI após a ampliação; redução do mundo rejeitada; ver 4.10).
Sessão 4: 17/11/2026 (perfil em cenas pesadas: o gargalo é banda de memória; ticks do adaptador; tela preta nos testes; ver 4.11).
**Próxima sessão: comece pela seção 11 (plano priorizado, reescrito na sessão 4).**

---

## 0. Regras de convivência (pedidos do usuário)

- **Responder sempre em português.**
- **Volume do console em 0 durante os testes**, principalmente quando o EmulationStation reinicia
  (`amixer -q sset Master 0`). Os scripts de `ferramentas/` já fazem isso. Quando o usuário estiver
  jogando, não mexa no volume dele.
- **Não feche o jogo se o usuário estiver jogando** sem perguntar. Confira antes:
  `ps -eo etime,args | grep '[u]nity6-gles3 /roms'`.
- Se o jogo estiver aberto, **instale o adaptador com `cp` para `.new` + `mv`** (troca atômica).
  `cp` direto em cima do `.so` carregado pode derrubar a sessão em andamento.
- Jogo aberto pelo ES roda como **root**: para encerrar, use `sudo kill` (o `sos-kill.sh` já faz).

## 1. Acesso e hardware

| Item | Valor |
|---|---|
| Console | Anbernic RG52 Mini, RK3562 (4× Cortex-A53 até 2,016 GHz), Mali-G52 (até 900 MHz configurado; o driver lista 1 GHz), 2 GB RAM |
| Painel | 720×1280 retrato; o sistema mostra em 1280×720 paisagem (o SDL do sistema gira a janela GL) |
| SO | dArkOS (Debian 13, kernel 5.10), EmulationStation (`systemctl … emulationstation`) |
| SSH | `ark@<IP-do-console>`, senha `ark` (o IP muda com a rede: já foi <IP-do-console>; ajuste `r.py`/`get.py`) |
| Port no console | `/roms/ports/Sea of Stars.sh` + `/roms/ports/seaofstars/` |
| APK | `/roms/ports/seaofstars/seaofstars.apk` (2,9 GB; o jogo lê dados dele, não apagar) |
| Corte térmico | 75 °C (trip 0), 85 °C, 115 °C; acima de 75 °C a CPU é estrangulada (`thermal-cpufreq-0`) |

Ferramentas no PC: `ferramentas/r.py` (roda comando via SSH: `python r.py "cmd" [timeout]` ou
`python r.py @arquivo.sh`) e `ferramentas/get.py` (`python get.py get|put origem destino`).
No Git Bash use `export MSYS_NO_PATHCONV=1` antes de passar caminhos `/roms/...`, e caminhos
locais no formato `D:/...` (o Python do Windows não entende `/d/...`). Ambos têm o IP fixo no código.

## 2. Estrutura desta pasta

```
console/roms/ports/            <- espelho do que fica no cartão (sem APK, sem dados extraídos, sem saves)
  Sea of Stars.sh              <- entrada do menu Ports
  seaofstars/
    launch.sh                  <- variáveis de ambiente do jogo (o lugar das opções)
    run-console.sh, run-native.sh, recover.sh, zram-session.sh, memory-watch.py, backup-saves.py
    setup.py                   <- 1ª execução: extrai lib/ e assets/ do APK (~3 GB)
    unity6-gles3               <- loader Android/Unity 2022 (binário, sem fonte; vindo do port do Children of Morta)
    smq-loader                 <- loader antigo (não usado aqui)
    libsmq-adapter.so          <- adaptador compilado (LD_PRELOAD do loader)
    adapter/smq-adapter.c      <- fonte do adaptador (herdado + tudo do Sea of Stars marcado "Sea of Stars:")
    adapter/sos-imports.c      <- incluído pelo smq-adapter.c: imports Android/Wwise, GL, ganchos no libunity
    adapter/sos-vk.c           <- incluído pelo sos-imports.c: ponte Vulkan, exibição, cinemáticas
    runtime/, controls/, licenses/, LEIA-ME.txt
ferramentas/                   <- scripts de teste (ver seção 7). Sessão 2: go-game.sh, exp.sh, batch.sh, lista1-3.txt,
                                  wait-exp.sh, long.sh, wait-long.sh, title-test.sh, opt-test.sh (copiar p/ /home/ark)
  referencia-hdloader/         <- vk_bridge.cpp / vk_fake.inc do port do Hades (base da ponte Vulkan)
```

No console ainda existem (não copiados): `lib/` e `assets/` (extraídos do APK), `home/` (saves,
`vulkan_pso_cache.bin`), `reports/`, `launch.log`, e o arquivo-chave **`desempenho`** (ativo: 960×540).

**Compilar o adaptador (no console):**
```
cd /roms/ports/seaofstars/adapter
gcc -O2 -fPIC -shared -nostdlib smq-adapter.c -o /tmp/t.so && cp /tmp/t.so ../libsmq-adapter.so.new && mv -f ../libsmq-adapter.so.new ../libsmq-adapter.so
```
(Avisos de `sscanf` implícito são antigos, do código herdado. Não há headers do Vulkan no console:
as structs Vulkan estão declaradas à mão em `sos-vk.c`.)

## 3. Como o jogo sobe (cadeia)

`Sea of Stars.sh` → `systemd-run … run-console.sh` (para o ES, backup dos saves, trava de display)
→ `launch.sh` (variáveis, perfmax, modo `desempenho`) → `run-native.sh` (escolhe o Mali do firmware,
painel retrato → glibc/SDL do sistema) →
`ld-linux --preload libsmq-adapter.so ./unity6-gles3 <pasta>`.

O loader carrega `libmain/libunity/libil2cpp` do APK extraído, emula JNI/Java, EGL/GLES (fachada
"GLES2 bridge"), OpenSL ES, Choreographer etc. O adaptador intercepta funções do SDL/libc via
LD_PRELOAD e chama funções exportadas pelo loader (`nx_load`, `nx_relocate`, `nx_run_init`,
`nx_find_mod`, `nx_lookup_in`, `slCreateEngine_shim`, `sl_IID_*`…).

- Unity do APK: **2022.3.62f3**, IL2CPP, arm64. Children of Morta (base) é 2022.3.62f2.
- Áudio do jogo: **Wwise** (`libAkSoundEngine.so`) → OpenSL ES do loader → SDL/ALSA.
- Entrada: SDL GameController → loader → eventos Android → Unity → **Rewired** (controle do jogo).

## 4. O que foi feito, em ordem (problema → causa → solução → onde)

### 4.1 Base do port
Cópia da infraestrutura do `childrenofmorta` (scripts, loader `unity6-gles3`, runtime, adaptador).
`setup.py` reaproveitado (detecta Unity 2022 → loader `unity6-gles3`). `launch.sh`:
`SMQ_LOAD_LIBS=lib_burst_generated.so,libAkSoundEngine.so`, `SMQ_JNI_ONLOAD=libAkSoundEngine.so`.

### 4.2 Wwise sem imports e travando
- **Imports não resolvidos** (18) no `libAkSoundEngine.so`: `slCreateEngine`, `SL_IID_*`,
  `AAssetManager_*`, `__strncpy_chk2`, `__strrchr_chk`, `pthread_setschedparam`, `freopen64`,
  `mkstemp`. → `sos_fix_imports()` percorre RELA/JMPREL do módulo e preenche: OpenSL → shim do
  loader (`slCreateEngine_shim`, `sl_IID_*` minúsculo); `SL_IID_ANDROIDCONFIGURATION` → IID próprio;
  AAsset → implementação sobre `assets/`; bionic → versões simples. (`sos-imports.c`)
- **Travava em `AkInitializer.Awake`** (semáforo do alocador nunca liberado): os construtores
  (init_array) dos módulos extras não rodavam. → `nx_run_init(mod)` depois do relocate.
  (`smq-adapter.c`, bloco `SMQ_LOAD_LIBS`; `SOS_NO_RUN_INIT=1` desliga)

### 4.3 Gráficos: o APK só tem shaders Vulkan
Diagnóstico: o loader levava a Unity ao renderer GLES2 ("shader platform 5 not available");
forçar GLES3 (patch de globais do parser de argumentos) deu "OpenGL ES 3 was not built". Ou seja:
**só Vulkan**. Pelo caminho ficaram correções úteis no GL (`sos-imports.c`):
`GetQueryivEXT` pedido sem o prefixo `gl` (eglGetProcAddress com nova tentativa) e fallback do
`dlsym` do libunity para o Mali. O patch de GLES (`SOS_FORCE_GLES`) ficou só como diagnóstico.

**Ponte Vulkan** (`sos-vk.c`), no estilo do `vk_bridge`/`vk_fake` do Hades:
- O `dlsym` do libunity (GOT interceptada) devolve `b_gipa` para `vkGetInstanceProcAddr`;
  o resto vai ao `libvulkan.so.1` do sistema (Mali g29p1).
- Anuncia `VK_KHR_android_surface`; esconde `VK_KHR_get_surface_capabilities2`, `VK_KHR_display` etc.
- **Surface e swapchain falsos**: imagens próprias; `vkAcquireNextImageKHR`/`vkQueuePresentKHR`
  emulados; trava única na fila (`vkQueueSubmit`).
- **Exibição**: no `SDL_PollEvent` interceptado (thread principal do loader, onde está o contexto
  GL da janela SDL) o quadro vai para a janela GL e `SDL_GL_SwapWindow` real.
- `ANativeWindow_getWidth/Height` do loader devolviam 720×1280 (painel) → imagem cortada.
  Interceptados no libunity para devolver o tamanho da ponte.
- `DARKOS_VK_ROTATE_DISABLE=1 NODEVICE_SELECT=1` no launch.sh (a rotação é do SDL/GL).

**Evolução da exibição:**
1. Cópia: imagem → buffer visível à CPU → `glTexSubImage2D`. Bug: só mostrava o último quadro
   enviado; com a GPU ocupada nunca estava pronto (thread principal e de render em sincronia).
   → números de sequência por imagem; mostra o **mais novo já copiado**.
2. **Zero-copy (atual)**: imagens lineares exportadas e importadas no GL com
   `EGL_EXT_image_dma_buf_import` (DRM fourcc ABGR8888) + `glEGLImageTargetTexture2DOES`.
   - **Bug do driver**: export `DMA_BUF` devolve sucesso com `fd=-1`. Com **`OPAQUE_FD`** o fd
     devolvido já é dma-buf (`/proc/self/fd/N -> /dmabuf:`). Ver `ferramentas/zctest.c`.
   - Com 3 imagens o jogo esperava imagem livre (22 s de espera em 900 quadros) → **5 imagens**.
   - `glFinish` por quadro travava a thread da Unity → **fence EGL** não bloqueante
     (`zc_release_later`/`zc_release_check`).
   - Ganho medido no título: 25 fps vs 22–24 com cópia. `SOS_NO_ZEROCOPY=1` volta à cópia.

### 4.4 Boot preso na arte de abertura: Google Play Games
`PlatformManager` → `GooglePlayPlatform.Initialize` espera o callback de autenticação, que nunca
chega. → depois de ~6 s: `GooglePlayPlatform.OnAuthenticateFail()` e, se ainda não terminou,
`Manager<PlatformManager>.OnInitializationDone()` (`sos_platform_tick`, `smq-adapter.c`).
Saves só locais (`home/`). `SOS_NO_AUTHFIX=1` desliga.

### 4.5 Cinemáticas (12 MP4 1080p H.264 + AAC em `assets/Cinematics`)
A Unity no Android usa MediaCodec, que não existe aqui; o `DefaultSoSVideoPlayer` esperava para sempre.
- **Detecção** (IL2CPP, `sos_video_tick`): `DefaultSoSVideoPlayer.videoEndCallback != null` →
  `VideoPlayer.url` (ex.: `jar:file://…apk!/assets/Cinematics/SOS001.mp4`) → arquivo extraído.
  Instância em **cache com gchandle**, nova busca `FindObjectsOfType` só a cada 10 s
  (antes eram 4×/s e pesavam na thread principal).
- **Reprodução** (`sos-vk.c`): ffmpeg do sistema com **`h264_rkmpp`** (hardware) → **NV12** cru
  por pipe → conversão de cor e escala em **shader** (antes: swscale na CPU, ~9 fps).
  **Thread leitora** do pipe (3 MB/quadro, pipe de 1 MB: lendo só a 30 Hz saía ~10 fps). Hoje ~23–24 fps.
- **Áudio**: o ffmpeg do dArkOS **não tem saída ALSA** → segundo ffmpeg → `aplay -D default`
  (respeita o volume). Fechar o pipe derruba o vídeo; o shell mata o aplay.
- **Textos da abertura**: o `VideoPlayerManager` dispara eventos pelo tempo do player. →
  `get_CurrentVideoTime` (double) trocado na **vtable** do `DefaultSoSVideoPlayer` e no MethodInfo
  pelo relógio do nosso vídeo; a tela do jogo é **somada (blend aditivo)** sobre o vídeo.
- **Fim**: chama `DefaultSoSVideoPlayer.VideoPlayer_OnLoopPointReached(videoPlayer)`.
- **START** pula (consulta `SDL_GameControllerGetButton(…, 6)`; o loader não usa eventos).
- **Pulo feito pelo próprio jogo**: se `videoEndCallback` volta a nulo, o ffmpeg para.
  ⚠️ **compilado e instalado, ainda não testado.**

### 4.6 Entrada
- Botões no RG52 (layout Nintendo, segue as letras impressas): **A (direita) confirma**,
  **B (baixo) volta**, **Start** avança o título ("Press ☰"). Log: botão de baixo → `BUTTON_A` (96),
  direita → `BUTTON_B` (97), mas o jogo confirma com a direita.
- **Direcional chegava como `KEYCODE_DPAD_*`**, que a Unity entrega como **setas de teclado** → o
  Rewired alternava teclado/joystick como "controlador ativo". → o adaptador **esconde os botões
  do direcional do loader** (`SDL_GameControllerGetButton` 11–14 → 0) e o direcional vira o
  **eixo do analógico esquerdo** (`SDL_GameControllerGetAxis`). Rewired agora vê sempre
  "Xbox 360 Controller (Joystick)". `SOS_DPAD_KEYS=1` / `SOS_NO_DPAD_AXIS=1` voltam ao antigo.
- O controle se apresenta como "Microsoft X-Box 360 pad" 045e:028e (código herdado do Cuphead).

### 4.7 Desempenho já aplicado
`perfmax` durante o jogo (CPU/GPU/DMC em performance) e `perfnorm` no fim; arquivo-chave
`desempenho` → `SOS_VK_W=960 SOS_VK_H=540` (**ativo agora**); zero-copy; vídeo por hardware;
detector de cinemática em cache; limite de 30 fps do loader (`ST_FPS=30`).
**Sessão 2 (ativo por padrão no `launch.sh`):** HBAO desligado + sombras 1024 (ver 4.8). **Sessão 3:** UI desenhada após a
ampliação (ver 4.10). Opcional: arquivo `escala` (reduz o mundo; artefatos — rejeitado pelo usuário).
**Sessão 4:** ticks do adaptador limitados a 1 a cada 4 ms (`SOS_TICK_MS`, padrão no código; ver 4.11).
No console hoje: `desempenho` existe; `escala` e `graficos-originais` não existem.

### 4.8 Sessão 2 (16–17/11): onde a GPU gasta e as alavancas que funcionam
- **O mundo já é desenhado em 640×360** (`ResolutionController.referenceResolution`, `PixelPerfectCamera`); a ponte
  (960×540) só recebe a imagem ampliada + UI. Por isso baixar `SOS_VK_W/H` quase não ajudava.
- **Perfil Vulkan** (`SOS_VK_PASSLOG=1`, `sos-vk.c`): por quadro na biblioteca do prólogo: **30 passes 640×360**,
  2× 2048² (sombras), 1024² (reflexo da água), 1024×32 (LUT), pirâmide 320×180/160×90/80×45, 1 final 960×540,
  ~135 draws. O jogo usa `vkCmdBeginRenderPass2KHR`.
- **O asset do URP É alcançável**: `Resources.FindObjectsOfTypeAll(UniversalRenderPipelineAsset)` devolve 1 instância
  (os getters estáticos continuam nulos). Campos são `m_*` privados e o URP os lê a cada quadro → mudar em tempo real funciona.
  Valores originais: renderScale 1, HDR 1, MSAA desligado (valor 1; o rótulo "_2x" do dump é errado: nomes de enum
  são pelo índice, não pelo valor), sombra principal e adicional 2048, distância 100, LUT 32, upscale PixelAA.
- **Renderer features** (38, ScriptableObjects): `Resources.FindObjectsOfTypeAll(ScriptableRendererFeature)` +
  `SetActive(false)`. Lista: Portal*, SnowTrail, WaterReflection, FullscreenTransition, LevelFinalColor,
  HardwareOverload, HBAORendererFeature, FishingCameraMask, BlurCS, TemporalBlur, RenderObjects, FleshmancerIllusion.
- Ferramentas novas no adaptador: `SOS_FIND_CLASS` (lista classes/campos/métodos por trecho do nome),
  `SOS_SET`/`SOS_SET_DUMP`/`SOS_SET_AT` (escreve/mostra campos de qualquer objeto vivo ou asset),
  `SOS_OFF_FEATURES`/`SOS_LIST_FEATURES`, `SOS_VK_PASSLOG`, `SMQ_DUMP_AT` (atraso do 1º dump), dump de int2/float2/Rect.
- ⚠️ `-nostdlib`: não use `__atomic_*` (o gcc chama `__aarch64_ldadd8_relax`, inexistente → "symbol lookup error").
- ⚠️ Menu do título: **Continue fica em cima e já vem selecionado**; "down" leva a New Game (as capturas `.rgba`
  são de cabeça para baixo, o que engana). O save do usuário (`SOS_SaveSlot99`) cai na cinemática de abertura: START pula
  e o jogo segue para a biblioteca (cena de teste estável, caixa de diálogo parada).

**Experimentos (biblioteca, partida a <61 °C, média de 4 janelas de 300 quadros; teto 30 fps):**

| Ajuste | fps | GPU |
|---|---|---|
| base | 21,8–21,9 | 98–99% |
| sombras 512 | 22,4 | 98% |
| sem sombras | 23,6 | 98% |
| sem HDR | 22,4 | 98% |
| **sem HBAO** | **25,5** | 98% |
| todas as features desligadas | 26,9 | 97% |
| **renderScale 0,75** (480×270) | **26,4** | 89% |
| **renderScale 0,667** (426×240) | **29,5** | 78% |

| sem HBAO + renderScale 0,85 | 26,5 | 87% |
| **sem HBAO + renderScale 0,75** | **29,6** | 78% |
| **sem HBAO + sombras 1024** (padrão novo) | **26,6** | 98% |
| água / blur / overload+cor final desligados | 21,6–22,2 | 98–99% (sem ganho) |

**Sessões longas (biblioteca, ~14 min, `long.sh`):** padrão novo começa em 26,7 e estabiliza em **24,5–25** fps
(83 °C, GPU oscilando 400–900 MHz pelo power_allocator, CPU 1,2 GHz); padrão + `escala` 0.75: **29,6–29,8 fps
estáveis** o tempo todo (84 °C, GPU ~70%).

renderScale reduz também a UI (o texto da caixa de diálogo fica serrilhado, mas legível; 0,85 deforma mais que 0,75).
Decisão aplicada no `launch.sh`: HBAO off + sombras 1024 por padrão (sem diferença visível); `escala` é opcional.

### 4.9 Menu de configurações do título (corrigido na sessão 2)
- Sintoma: a engrenagem abria a tela, o controle não navegava, e ao sair o título voltava sem logo e sem botões.
- Causa: `OptionsScreenMobile` consulta o **Firebase Crashlytics** (item "relatório de falhas"); sem Java/Play Services o
  construtor estático de `Firebase.Crashlytics.Crashlytics.PlatformAccessor` lança `TypeInitializationException` e o
  `Init` da tela parava no meio (sem seleção inicial, sem o callback de fechamento → `TitleScreen.OnOptions_Closed`
  nunca vinha). Achado com `SOS_INVOKE` + `sos_print_exc` (`il2cpp_format_exception`).
- Correção (`sos_stub_tick`, ligada por padrão; `SOS_NO_CRASHFIX=1` desliga): os 5 métodos estáticos públicos de
  `Firebase.Crashlytics.Crashlytics` viram `mov x0,#0; ret` (código nativo sobrescrito; confere o nome no MethodInfo+0x18).
  `SOS_STUB="Ns.Classe::Metodo/nargs,..."` serve para outros casos.
- Uso: no título, **cima** leva à engrenagem, **A** abre; direcional navega; **Select** fecha (é o "voltar" do Android
  na tela mobile; B não fecha, mas também não trava mais). O título volta inteiro.
- ⚠️ `SOS_INVOKE` chama métodos fora da thread principal da Unity: abrir telas por ele derrubou o jogo
  ("Graphics device is null"). Use só para diagnóstico de lógica, não de UI.
- `SOS_EXC_LOG=1`: registra (até 40) exceções que voltam ao nativo no modo quieto, com mensagem.

### 4.10 Sessão 3 (17/11): UI depois da ampliação; redução do mundo descartada
- **Como o jogo desenha** (sonda nova `SOS_CAM_PROBE`): a `RpgCamera` (Base, renderer `EclipseDeferredRenderer`, customizado
  da Sabotage) tem uma `PixelPerfectCamera` (`m_UpscaleRT=1`, ref 640×360, PPU 24): o mundo vai para uma textura 640×360
  e é ampliado no passe final (o único passe 960×540). A UI é a `UICamera(Clone)` (Overlay, camada 0x20, canvas Screen
  Space-Camera, escala 1,5) empilhada na RpgCamera → entrava na textura pequena (por isso `m_RenderScale` deixava o texto grosseiro).
- **Aplicado (padrão no `launch.sh`)**: `EclipseDeferredRenderer.renderOverlayUIPassAfterFinalBlit=1` (campo estático do
  próprio renderer, padrão 0; passes `m_DrawOverlayUIPassAfterFinalBlit`/`m_DrawCameraUIPassAfterFinalBlit`), via
  `SOS_SET_STATIC` (novo). A UI passa a ser desenhada depois da ampliação, na resolução da tela. Sem custo: o padrão mediu
  **27,5–28,4 fps** na biblioteca (frio), contra 26,6 na sessão 2 — provavelmente por tirar a UI do pipeline do mundo.
- **Redução do mundo: tecnicamente resolvida e REJEITADA pelo usuário.** Escala 0,75 + UI após o blit dá 29,7 fps com texto
  nítido, mas a pixel art reduzida em escala não inteira (4 px → 3) ganha artefatos visíveis/cintilação. Nenhuma suavização
  resolve (bilinear borra tudo). O usuário pediu para não seguir com 0,75; `escala` ficou só como opção (sem arquivo = 640×360).
  O mesmo vale para "res=80" (port do Hades): Hades é arte pintada/3D; aqui só escalas inteiras ficam limpas.
- **Descartado nesta sessão** (não repetir):
  - `PixelPerfectCamera.useIntermediateResolution/intermediateResolution=960x540`: sobe a resolução do MUNDO (passes 720×405), 24,5 fps.
  - UICamera como Base (`m_CameraType=0`, `clearFlags=Nothing`, fora da pilha; código `SOS_UI_NATIVE`): UI nítida, mas o
    renderer usa textura intermediária e o mundo some (fundo preto). HDR da UICamera já era falso.
  - `GameResolutionController.referenceResolution=480x270`: outro componente recalcula `orthographicSize` com PPU 24 → zoom
    de 33%. (Só `PixelPerfectCamera` `m_RefResolutionX/Y=480/270` + `m_AssetsPPU=18` dá o enquadramento certo, 29,6 fps.)
  - `SMQ_RES=960x540` (janela menor, para o RGA ampliar): o SDL do dArkOS ignora e cria a superfície 1280×720; 27,4 vs 27,5.
  - **Rotação**: já é feita pelo **RGA** (o SDL do sistema chama `c_RkRgaBlit`/`librga.so.2`), não pela GPU. O único custo
    de GPU da exibição é o quad 960×540 → 1280×720 do `sos_vk_show`. Tirar o GL do caminho (RGA direto da imagem Vulkan
    para a tela) daria poucos %, com muito risco (tomar o DRM do SDL). Não vale agora.
  - Pós-processamento (padrão 28,4): **sem bloom 29,2** (+0,8; some a pirâmide 320×180/160×90/80×45) — o usuário prefere
    manter o bloom (pouco ganho, perda visual); sem camada overwater (`TransparentQuality.drawOverwaterLayer`) 27,2;
    sem névoa (`RelativeFog`/`LinearFog` active=0) **16,9 com 6× mais draws** (quebra algo; não usar).
- **Perfil por aparelho (pergunta do usuário: no GammaOS/Android "roda liso")**: o código do jogo não tem lógica de qualidade
  por aparelho (só `MobileResolutionManager`, que ajusta proporção; `VideoSettings` é de PC); `QualitySettings` não expõe nível
  (stripping). Conclusão: mesmas configurações gráficas; a diferença no Android viria de driver Mali da fabricante, térmica/DVFS
  ajustados e ritmo de quadros (Swappy), não de um "modo leve" escondido.
- Renderer: as classes são `EclipseDeferredRendererData` (várias instâncias; a principal: Forward, `m_TransparentLayering=1`,
  `m_MergeTransparentLayeringPasses=1`, `m_BloomSource=Everything`, clustering), `EmptyRendererData`, `ForwardRendererData`
  (asset: `m_DefaultRendererIndex=1`). Não existe `UniversalRendererData`.
- Volume (biblioteca): Bloom (threshold 1,6, intensidade 1), TransparentQuality (overwater 1), RelativeFog, LinearFog,
  ColorLookup, Tonemapping, ColorAdjustments, ChromaticAberration, ShadowsMidtonesHighlights, WaterReflection, HBAO etc.

### 4.11 Sessão 4 (17/11): cenas pesadas, ticks do adaptador, tela preta
Pedido do usuário: plano para mais fps sem perda visível. Pausada pelo usuário no meio do teste A/B da profundidade D24S8.

**Fase 0 — padrão atual quente (`long.sh`, 900 s, biblioteca):** estabiliza em **26,6–27,1 fps a 77–78 °C** (CPU 1,2 GHz,
GPU 900 MHz/98%). Melhor que a sessão 2 (24,5–25 a 83 °C). Ritmo na biblioteca (`SOS_VK_PACING`): média 36,5–37,9 ms,
20–65 de 300 quadros >40 ms, 1–4 >66 ms, máx. ~110 ms.

**As cenas reais são outras.** O usuário jogou durante dois testes (chegou à caverna com combate, ao mapa-múndi e a uma vila
externa) e isso mostrou o que a biblioteca escondia:

| Cena | draws/quadro | fps | GPU | Observação |
|---|---|---|---|---|
| Biblioteca (prólogo) | ~131 | 27 | 98% | limitada pela GPU |
| Combate (caverna) | variável | 17–19 | — | |
| Vila externa | ~840 | 17,7–18,2 | 71–96% | **DMC (controladora de RAM) 99–105%** a 928 MHz (o máximo) |
| Mapa-múndi | ~1.700 | **14,0** (travado) | 66% | |

- Troca de cena: +230 MB de RSS, 26+46 pipelines compilados (~40 ms, irrelevante) e um engasgo de 3,5–4,9 s; com a RAM
  disponível em ~150 MB o sistema joga ~180 MB para a zram. Pressão de memória alta nas cenas grandes (62 MB livres, 245 MB
  em swap, 208 MB disponíveis na vila).
- **Perfil por thread na vila** (`top -H`, padrão novo): UnityMain 69%, UnityGfxDevice 43%, outra thread "UnityMa…" 41%,
  mali-cmar 20%, 3 Job.Worker ~10–14%. **Nenhuma thread no limite** → não é gargalo de uma thread de CPU; é GPU + banda de
  memória. DMC: `available_frequencies` 324/528/780/928 MHz, já em 928 (perfmax). Não há como subir: só gastar menos banda.
- Térmica: `thermal_zone0` power_allocator, sustainable_power 685, k_po 70, k_pu 140, k_i 10; trips 75/85/115 °C; cdev0
  (GPU devfreq) e cdev1 (cpufreq) com **peso 1024 cada**. A CPU começa a cair já ~73 °C (2,016 → 1,608 → 1,2 GHz).

**Ticks do adaptador (aplicado, padrão):** no modo quieto (`SMQ_ILQUIET=1`) o `il_trace_invoke` chamava `il_skip_tick` em
**todo** `il2cpp_runtime_invoke` (o Unity chama Update/eventos por ali: ~8.200/s na vila), e cada tick faz ~16 `getenv()`.
Medido com `SOS_TICK_STATS=1`: **255–275 ms de CPU por segundo (~26% de um núcleo)**. Agora os ticks rodam no máximo a cada
`SOS_TICK_MS` (padrão 4 ms; 0 = antigo): ~110 ticks/s, **10–35 ms/s**. Todos os ticks já tinham agenda própria em ms, nada muda
de comportamento. Na vila o fps foi 17,7 → 18,0 (dentro do ruído; a cena não é limitada pela thread principal), mas é CPU e
calor a menos. (`smq-adapter.c`, `il_trace_invoke`.)

**Rastreio de quadro (Fase 1, `SOS_VK_PASSLOG=1` + `SOS_VK_FRAME_AT=s` ou `touch /tmp/sos-frame`):** 40 passes no quadro da
biblioteca. Conclusões:
- Usos: cor `0x97` (TRANSFER_SRC|DST, SAMPLED, COLOR, INPUT_ATTACHMENT) e profundidade `0xa7` em **todas** as imagens → pelo
  `usage` não dá para provar que um store é dispensável (precisaria rastrear descritores). Ganho estimado de trocar stores por
  DONT_CARE: ~2%. Adiado.
- **Nenhuma imagem com STORAGE** → AFBC não está sendo perdido (ideia descartada).
- HDR já é **B10G11R11** (11 imagens); RGBA16F só no LUT 1024×32 e num alvo 640×360 (passe r26) → trocar formato HDR não rende.
- **Profundidade D32S8** (fmt 130) em 4 alvos 640×360, LOAD/STORE em ~10 passes; a tela usa D24S8 (129). Implementado
  `SOS_VK_D24=1`: a ponte diz ao Unity que 130 não serve como anexo de profundidade (FormatProperties/ImageFormatProperties,
  versões 1 e 2) se 129 servir; o próprio Unity passa a criar D24S8. **Compilado e instalado, NÃO medido** (o teste A/B foi
  interrompido; a primeira execução vai recompilar pipelines por causa do formato novo). Conferir capturas (z-fighting).
- Sequência típica: 640×360 RGBA8 → máscara R8 1024² → sombras D16 1024² (2 passes) → LUT → G-buffer/iluminação em
  B10G11R11 + D32S8 (passes 6–24, várias idas e voltas LOAD/STORE entre i1370/i1371) → bloom (pirâmide 640→80 e volta, DC/ST)
  → passe de UI → final 960×540 (D24S8 DC/DC). Os draws por passe saem 0 no rastreio (gravados fora de ordem/em outro command
  buffer); a contagem por 10 s funciona.

**Tela preta nos testes (corrigido):** o protetor de tela "black" do EmulationStation só desliga a luz de fundo
(`/sys/class/backlight/backlight/brightness` = 0). Os roteiros esperam o console esfriar com o ES parado → o protetor liga →
o `run-console.sh` encerra o ES e a luz fica desligada (o jogo roda normalmente, a tela fica preta). Correção no
`run-console.sh` (igual ao `/usr/local/bin/pause.sh` do dArkOS): depois de parar o ES, se o brilho é 0, restaura
`/run/darkos-brightness` (o do usuário: **60**) ou `/var/local/cur_bright.state`. Abrindo pelo menu isso não acontecia.

**Outros:**
- `tombstone_00` de 17/11 08:56 é da sessão 3 (crash dentro de `sos_cam_probe`, só com `SOS_CAM_PROBE=1`); não afeta o jogo.
- Limite de capturas `SOS_SHOT_TRIGGER` 30 → 60 no código (mas os arquivos saíram só até `tela-29`: há outro limite; não investigado).
- O "Continuar" do roteiro caiu na **vila** nos testes depois que o usuário jogou, embora `SOS_SaveSlot99.sos` não tenha mudado
  (data 16/11 14:42). Não investigado; na última execução (`base_vila`) caiu num ponto mais leve (25,5 fps, GPU 97%, ~300 draws).
  → **Os testes A/B só valem se a cena for a mesma: conferir a captura de cada experimento.**

## 5. Medições (as confiáveis)

| Situação | fps | GPU | CPU | Obs. |
|---|---|---|---|---|
| Biblioteca (prólogo), 1280×720, cópia | ~22 | 98–100% @900 MHz | ~47% usada | limitado pela GPU |
| Título, 1280×720, zero-copy | ~25 | — | — | cópia: 22–24 |
| Título, 960×540, zero-copy | 26–27 | — | — | |
| Vídeo (cinemática) | 30 (cap) | 15–20% | — | vídeo ~23–24 fps reais |
| Sessão do usuário, 960×540, cena pesada | **11–14** | 65–99% | thread principal 86% | **81 °C**, CPU estrangulada a 1,4–1,6 GHz, RSS 1,5 GB, swap crescendo |
| Biblioteca, padrão da sessão 3 (UI após blit), frio | **27,5–28,4** | 90–96% | CPU 1,2 GHz | 4 janelas de 300 quadros, partida <60 °C |
| Biblioteca, mesmo padrão, **quente** (sessão 4, 15 min) | **26,6–27,1** | 98% | 1,2 GHz | 77–78 °C |
| Vila externa (sessão 4) | 17,7–18,2 | 71–96% | 1,2–1,4 GHz | **DMC 99–105%**; nenhuma thread no limite |
| Mapa-múndi (sessão 4) | 14,0 | 66% | 1,2 GHz | ~1.700 draws/quadro |

RAM: o jogo usa 1,2–1,5 GB (de 1,97). Cache de pipelines Vulkan é salvo (`home/vulkan_pso_cache.bin`).

## 6. Problemas abertos (resumo; o plano detalhado está na seção 11)

0. **Sessão 4: o desempenho real é o das cenas grandes (14–18 fps), limitadas por banda de memória/GPU** (4.11). A biblioteca
   (27 fps) não representa o jogo. Teste A/B de `SOS_VK_D24=1` pendente.
1. **Desempenho**: ver 4.8. Padrão novo 26,6 fps (biblioteca, frio); com `escala` 0.75 ~30. Térmica: governador
   `power_allocator` (685 mW sustentáveis, atua a partir de 75 °C, alvo 85 °C) divide o orçamento entre CPU e GPU;
   com a GPU no limite a CPU cai para 1,2 GHz. Não mexer nos limites térmicos sem o usuário pedir.
   Ideia aberta: UI nítida com mundo reduzido (hoje a UI segue o renderScale).
   ⚠️ Benchmarks "base" agora precisam de `graficos-originais` (ou `SOS_OFF_FEATURES= SOS_SET=` vazios).
2. **Validar as duas correções não testadas**: pulo da cinemática pelo próprio jogo e o detector
   em cache (procurar no `launch.log`: `pulo do proprio jogo`).
3. ~~Engrenagem do título~~: **corrigido** (seção 4.9). Pendente opcional: fazer B fechar as opções (hoje é Select).
4. Durante um teste apareceram eventos de botões que o roteiro não apertou (L2, R2…). Pode ter
   sido o usuário mexendo — **confirmar com ele**; se não, investigar entrada fantasma.
   (Sessão 4: o avanço de cena durante os testes foi o usuário jogando, confirmado; a tela preta era o protetor de tela do ES.)

## 7. Como testar sem se perder (aprendido a duras penas)

- **Navegação cega por tempo falha**: o boot varia muito. Use sinais do `launch.log`:
  `PlatformManager.OnInitializationDone` (cedo demais), `TitleScreen.bnk` (ainda nos logos),
  depois **+60 s** → Start, +7 s → Start (abre o menu). `ferramentas/run-input.sh` faz isso.
- **O save do usuário muda o caminho**: "Continuar" pode cair na cinemática ou direto no jogo.
  Start no meio do jogo abre a pausa (GPU cai para ~5% e a medição fica inútil).
- **Sempre confirme a cena com captura** antes de confiar no número:
  `SOS_SHOT_TRIGGER=1` + `touch /tmp/sos-shot` grava `reports/tela-NN-WxH.rgba` (RGBA, **de baixo
  para cima**: inverter na conversão). `ferramentas/sheet.py` monta mosaico PNG; `topng.py`/`crop.py`.
  (`SOS_VK_SHOT` só funciona no modo com cópia.)
- **Injetar botões**: `ferramentas/press.py` escreve em `/dev/input/event4` (rk3562-joystick):
  `start`, `east` (A), `south` (B), `up/down/left/right`, `x`, `y`, `select`.
- **Medir sem interferir**: `ferramentas/measure.sh` (carga/frequência de GPU e DMC, CPU,
  `top -H` por thread) + `grep st/fps launch.log` + `/sys/class/thermal/thermal_zone0/temp`.
- **Scripts de sessão**: `sos-test.sh`/`sos-play.sh` (abrem, esperam, fecham e religam o ES com
  volume 0), `sos-kill.sh` (encerra com sudo e restaura ES/volume). Ficam em `/home/ark/` no console
  (recoloque se sumirem).
- **Roteiros da sessão 2** (`ferramentas/`, copiar para `/home/ark/` e rodar `sed -i 's/\r$//'` neles):
  `go-game.sh` (espera <60 °C, título → Start, Start, A em Continue, Start pula a abertura → biblioteca; capturas a cada 20 s),
  `exp.sh` (go-game + resumo: fps médio, GPU, passes), `batch.sh lista.txt` (vários `exp` em sequência, em segundo plano
  com `setsid nohup`; resultados em `/home/ark/exp-results.txt`, telas em `/home/ark/shots/`), `wait-exp.sh` (espera N
  resultados), `long.sh` (sessão longa com temperatura/clocks), `title-test.sh` e `opt-test.sh` (menu do título / opções).
  Cada experimento leva ~11 min (6 de resfriamento). No Git Bash: `export MSYS_NO_PATHCONV=1` (senão o `get.py put` falha).
- **Sessão 3**: `batch.sh` agora também guarda o `launch.log` de cada experimento em `/home/ark/shots/<nome>.log` (antes o
  log da sessão seguinte apagava os dumps). `find-short.sh` (`EXTRA="SOS_FIND_CLASS=.." SECS=90`): sessão curta, só até o
  título, para buscas de classes/dumps que não precisam da cena. As experiências esperam o console esfriar abaixo de 60 °C
  (até 6 min com a tela parada no ES: o usuário pode achar que "não está rodando nada" — avisar). Capturas: o `flip.py` da
  sessão (inverte linhas, 1280×720) ficou só no scratchpad; `crop.py`/`topng.py` não invertem.
- **Sessão 4**:
  - `batch.sh` também guarda `/tmp/exp.out` em `/home/ark/shots/<nome>.out` (saída do `measure.sh`: GPU/DMC por segundo, `top -H`
    por thread e agora `vmstat 2 6` para ver swap in/out). Olhe a carga da **DMC** (`dmc_load`), não só a da GPU.
  - `ferramentas/frame_an.py <launch.log>`: analisa o rastreio de quadro (`[sos/frame]`): sequência de passes, imagens e
    load/store, stores candidatos a DONT_CARE, imagens com STORAGE, formatos.
  - Lançar teste em segundo plano: `python r.py "... (setsid nohup bash batch.sh lista.txt > /dev/null 2>&1 < /dev/null &); echo ok"`
    (sem o subshell entre parênteses o `r.py` fica preso no canal SSH e expira).
  - Listas da sessão: `lista5.txt` (tick antigo × novo), `lista6.txt` (perfil por thread), `lista7.txt` (padrão × D24, pendente).
  - `ferramentas/flip.py tela.rgba saida.png`: converte captura já na orientação certa (o `topng.py` não inverte).
  - Backup do adaptador como estava no fim da sessão 3: `/home/ark/libsmq-adapter.so.sessao3`. Instalado agora (sessão 4,
    com ticks limitados + rastreio + `SOS_VK_D24`): MD5 `b7cf47dcdfc4b29a5cb5f4191829f5bd`.
- **O console entra em descanso** (suspensão) quando fica parado no ES depois dos testes: o SSH cai ("Host inacessível") até
  o usuário acordá-lo. E o IP muda com a rede (<IP-do-console> ↔ <IP-do-console>): conferir antes de supor travamento.
- **Cuidado**: `pkill -f <padrão>` mata a própria sessão SSH se o padrão aparecer no comando.
  Use o `awk` dos scripts (`$0 !~ /awk/`).
- **IL2CPP no "tick"** (`il_skip_tick`, chamado a cada `runtime_invoke` no modo quieto): chamadas
  pesadas ou estáticas cedo no boot **travaram o jogo** (sondagens do URP). Mantenha leve e espaçado.

## 8. Variáveis úteis (launch.sh ou `ENV=` dos scripts)

| Variável | Efeito |
|---|---|
| `SOS_NO_ZEROCOPY=1` | exibição com cópia (3 imagens) |
| `SOS_VK_W/H` | resolução da ponte (o arquivo `desempenho` põe 960×540) |
| `SOS_VK_TRACE=1` | estatísticas da ponte a cada 300 quadros (esperas do acquire etc.) |
| `SOS_NO_VIDEO=1` / `SOS_VIDEO_NO_AUDIO=1` / `SOS_VIDEO_OFF=1` | cinemáticas puladas / sem som / detector desligado |
| `SOS_VIDEO_TEST=<mp4>` | toca um vídeo 30 s após abrir (teste do player) |
| `SOS_NO_VTIME=1`, `SOS_VIDEO_NO_COMP=1` | sem relógio do vídeo / sem composição |
| `SOS_DPAD_KEYS=1` | direcional volta a ser tecla |
| `SOS_INPUT_PROBE=1` | loga o que o Rewired vê (joysticks, controlador ativo) |
| `SOS_RENDER_SCALE=x` | **obsoleto e quebrado** (sondagens antigas); use o arquivo `escala` / `SOS_SET` |
| arquivo `graficos-originais` | desliga o padrão (HBAO off, sombras 1024, UI após o blit) |
| arquivo `escala` (ex.: `0.75`) | `m_RenderScale` do URP = escala do mundo (sem arquivo: 1; a UI continua nítida; artefatos na pixel art) |
| `SOS_SET_STATIC="Ns.Classe\|campo=v;.."` | escreve campos estáticos (padrão: `EclipseDeferredRenderer\|renderOverlayUIPassAfterFinalBlit=1`) |
| `SOS_CAM_PROBE=1`, `SOS_CAM_AT=s`, `SOS_CAM_DUMP=Classe,..` | lista câmeras/canvas/RenderTextures e faz dump das instâncias (3 rodadas a cada 40 s) |
| `SOS_UI_NATIVE=1` | experimento descartado: UICamera vira Base (fundo fica preto) |
| `SOS_OFF_FEATURES=A,B` / `SOS_LIST_FEATURES=1` | desliga / lista renderer features do URP (`all` = todas) |
| `SOS_SET="Classe\|campo=v\|..;.."`, `SOS_SET_DUMP=Classe,..`, `SOS_SET_AT=s` | escreve / mostra campos de objetos e assets vivos (int2: `campo=960x540`) |
| `SOS_VK_PASSLOG=1` | imagens criadas + render passes por tamanho e draws, a cada 10 s; sessão 4: também `[sos/rp]` (cada render pass criado: formatos, load/store), pipelines criados e tempo |
| `SOS_VK_FRAME_AT=s` / `touch /tmp/sos-frame` | (com PASSLOG) rastreia 2 quadros inteiros: cada passe com imagens (id, tamanho, formato, usage) e load/store; analisar com `frame_an.py` |
| `SOS_VK_PACING=1` | ritmo: a cada 300 quadros, média e quantos passaram de 40/50/66/100 ms, máximo |
| `SOS_VK_D24=1` | profundidade D24S8 em vez de D32S8 (esconde o 130 do Unity); **não medido ainda** |
| `SOS_TICK_MS=n` / `SOS_TICK_STATS=1` | intervalo mínimo dos ticks do adaptador no modo quieto (padrão 4; 0 = todo invoke, antigo) / invokes e custo dos ticks a cada 10 s |
| `SOS_FIND_CLASS=trecho,..` | lista classes (namespace, campos, métodos) ~20 s após o boot |
| `SOS_INVOKE="s:Classe::Metodo,.."` | chama método sem argumentos na 1ª instância (só diagnóstico; fora da thread principal) |
| `SOS_STUB="Ns.Classe::Metodo/n,.."`, `SOS_NO_CRASHFIX=1` | métodos viram "retorna 0" / desliga o stub do Crashlytics |
| `SOS_EXC_LOG=1` | registra exceções que voltam ao nativo (modo quieto) |
| `SOS_NO_AUTHFIX=1`, `SOS_NO_RUN_INIT=1`, `SOS_NO_PERFMAX=1` | desligam as respectivas correções |
| `SMQ_DUMP_INST=Classe[>campo]` | dump IL2CPP de instâncias (só no modo quieto, sem `SMQ_TRACE`) |
| `SMQ_TRACE=1`, `SMQ_JNI_FINDLOG=1`, `ST_INPUT_DIAG=1`, `ST_GLPROC_TRACE=1` | rastreios |

## 9. O que pode melhorar o desempenho (ideias, por ordem de expectativa)

O jogo é **limitado pela GPU** nas cenas de jogo (98–100% a 900 MHz em 1280×720), com a thread
principal também alta e o console esquentando. Ideias:

> Sessão 2: o caminho do 9.1 foi resolvido por `Resources.FindObjectsOfTypeAll` (ver 4.8). O texto abaixo é histórico.

### 9.1 Reduzir trabalho da GPU por dentro do jogo (maior potencial)
- **Já tentado e falhou**: achar o asset do URP para mudar `renderScale`/HDR/MSAA/sombras.
  `GraphicsSettings.currentRenderPipeline`, `defaultRenderPipeline`, `renderPipelineAsset`,
  `UniversalRenderPipeline.asset`, `RenderPipelineManager.currentPipeline` (inclusive o campo
  estático `s_currentPipeline`) e `Resources.FindObjectsOfTypeAll` → **todos nulos/vazios**, mesmo
  com o URP rodando (`DoRenderLoop_Internal` aparece no rastreio). `QualitySettings.get_renderPipeline`
  foi removido pelo stripping. E as sondagens a cada 2 s **travavam o boot** → hoje só rodam com
  `SOS_RENDER_SCALE`. Não insista nesse caminho do mesmo jeito.
- **Caminhos ainda não tentados**:
  - `UnityEngine.QualitySettings.SetQualityLevel(int, bool)` / `get_names` / `GetRenderPipelineAssetAt`
    (o asset pode estar por nível de qualidade);
  - pegar o asset pela **câmera**: `UniversalAdditionalCameraData` (componente da câmera) →
    `scriptableRenderer`/`m_RendererIndex`, ou o próprio `UniversalRenderPipelineAsset` via
    campo de algum componente do jogo que o referencie;
  - **opções gráficas do próprio jogo**: o jogo tem `ApplyVideoSettings`, `GetCurrentVideoSettings`,
    `VideoSettings`, `MobileResolutionManager` (lista de `ResolutionController`,
    `maxReferenceAspectRatio`…). Achar a classe de configurações de vídeo e chamar o "preset baixo"
    é provavelmente o caminho mais barato e seguro;
  - **pós-processamento**: componentes `Volume`/`VolumeProfile`, `PostProcessManager`,
    `DynamicVolumeManager`, `Sabotage.TimeOfDay.GlobalLighting`: desligar bloom/névoa volumétrica;
  - `QualitySettings.shadows`/`shadowDistance`, `globalTextureMipmapLimit = 1` (também alivia RAM e banda).
- Aplicar tudo **depois do título carregar** e com chamadas espaçadas (lição da seção 7).

### 9.2 Resolução
- `desempenho` (960×540) já ativo. Meio-termo possível: 1120×630 (`SOS_VK_W/H`).
- Se achar o URP: renderScale ~0,75 mantendo a UI nítida (melhor que reduzir tudo).

### 9.3 Calor e clock
- O console passa de 75 °C em uso contínuo (81 °C medido): estrangulamento da CPU. Baixar a carga
  da GPU também reduz o calor. **GPU a 1 GHz** (escrever `max_freq` em
  `/sys/class/devfreq/ff320000.gpu`) daria até ~+10%, mas agrava o calor: só com teste longo.
- Limitar o jogo a 25 fps em cenas pesadas pode dar mais estabilidade que oscilar entre 14 e 30.

### 9.4 CPU / thread principal
- Thread principal a 86% na cena pesada. Verificar se ainda há custo do adaptador por quadro
  (`il_trace_invoke` roda em toda invocação; `sos_video_tick` agora é barato).
- "Graphics jobs" da Unity dependem de flags de boot dentro do APK (`boot.config`); trabalhoso.
- Afinidade: thread leitora do vídeo/ffmpeg longe da thread principal.

### 9.5 Memória
- RSS 1,5 GB e swap crescendo na cena pesada: engasgos de swap. `globalTextureMipmapLimit` (9.1)
  é a alavanca mais eficaz. zram já é configurado pelo `zram-session.sh` (só se não houver swap).

### 9.6 Ponte (ganhos pequenos)
- Imagem final em **AFBC** (modifiers DRM via `VK_EXT_image_drm_format_modifier` + EGL com modifier)
  em vez de linear: menos banda na GPU no último passe. Trabalhoso, ganho incerto.

## 10. Pendências de limpeza / distribuição
- `LEIA-ME.txt` e `licenses/NOTICE.md` ainda citam textos herdados (Blasphemous/Children of Morta) em partes.
- Código de diagnóstico (`SOS_FORCE_GLES`, sondagens do URP, `SOS_INPUT_PROBE`) pode ser removido
  ou mantido atrás das variáveis.
- No console há `reports/session-*` e `home/` com o save do usuário — não apagar o save.

## 11. Plano da próxima sessão (reescrito no fim da sessão 4, 17/11/2026)

Antes de tudo: ler este documento, conectar (`ferramentas/r.py`, IP em `r.py`/`get.py`), conferir MD5 do espelho `console/` ×
console, ver se o usuário não está jogando (`ps -eo etime,args | grep '[u]nity6-gles3 /roms'`), volume 0 nos testes.
O usuário **pausou** a sessão 4 ("vamos pausar isso, por enquanto"): pergunte se retoma este plano antes de seguir.

**Diretriz do usuário (sessão 3, mantida)**: nada de reduzir a resolução do mundo (artefatos na pixel art) e nada de cortar
efeitos visíveis por ganho pequeno (ex.: bloom, +0,8 fps). Objetivo: ~28 fps **estáveis** com a imagem original.

**O que a sessão 4 mudou:** a biblioteca (27 fps, GPU) não é o problema; as áreas externas/mapa-múndi/combate dão 14–18 fps e
são limitadas por **banda de memória (DMC ~100%) + GPU**, sem thread de CPU no limite. Priorize cortar banda sem mudar a imagem.

### S4.1 Terminar o A/B da profundidade D24S8 (pronto para rodar)
- `lista7.txt` (`base_vila` × `d24_vila`). **Precisa de uma cena pesada fixa**: pedir ao usuário um save numa área externa ou
  no mapa-múndi em outro slot (não sobrescrever o 99) e apontar o roteiro para ele; conferir a captura de cada experimento
  (o "Continuar" já caiu em lugares diferentes). Comparar fps, `dmc_load`, ritmo e capturas (z-fighting/bordas).

### S4.2 Mais cortes de banda, sem efeito visual
- Stores dispensáveis (DONT_CARE) de profundidade/estêncil: rastrear `vkUpdateDescriptorSets`/`...WithTemplate` para saber
  quais imagens são amostradas; só então trocar storeOp nos render passes. Estimativa ~2% na biblioteca; pode ser mais na vila.
- Rodar o rastreio de quadro (`SOS_VK_FRAME_AT`) **na vila** e no mapa-múndi: os passes/alvos podem ser outros.
- Exibição: o quad 960×540 → 1280×720 + RGA também usa banda (pequeno).

### S4.3 Memória
- `vmstat` já está no `measure.sh`: medir si/so na vila. Se a zram troca o tempo todo, isso também gasta banda e CPU.
  Opções sem efeito visual: algoritmo da zram (`lz4` descomprime mais rápido que `lzo-rle`; mexe no sistema → pedir
  autorização), reduzir o que mais ocupa fora do jogo.

### S4.4 Térmica / divisão CPU×GPU (só com autorização do usuário)
- Pesos `cdev0_weight`/`cdev1_weight` (1024/1024) e `sustainable_power` (685). Nas cenas grandes a CPU fica em 1,2 GHz.
  Como a DMC é o limite, mais clock de CPU pode render pouco; medir antes de propor.

### S4.5 Ritmo
- Com 14–18 fps nas cenas grandes, um teto fixo não ajuda ainda; revisitar depois dos cortes de banda.

### Plano antigo (sessão 3) — estado
- 11.1 feito (sessão 4: 26,6–27,1 quente). 11.2 adiado (ver S4.5). 11.3 parcialmente feito (rastreio de quadro; ver 4.11).
  11.4 feito em parte (vila/caverna/mapa-múndi medidos, sem save fixo). 11.5 = S4.4. 11.6 continua valendo.

### 11.1 Sessão longa com o padrão atual (prioridade)
- `TOTAL=900 setsid nohup bash long.sh > /home/ark/long-result.txt` (sem ventilador; o usuário pôs o console perto de um
  ventilador uma vez — registrar se acontecer). Saber onde o padrão novo (UI após blit) estabiliza: na sessão 2 caía de
  26,7 para 24,5–25 a 83 °C.

### 11.2 Ritmo estável (se cair para ~25 quente)
- Limite opcional de fps (25 ou 28): `ST_FPS`/`ST_FRAME_US` do loader (`fps60` mostra o padrão) e `SMQ_TARGET_FPS`. Criar
  arquivo `fps25` e medir regularidade (tempos de quadro, não só média) e temperatura em `long.sh`.

### 11.3 O que são os ~24 passes 640×360 restantes
- Estender `SOS_VK_PASSLOG`: formato dos anexos e load/store ops por passe (vkCreateRenderPass2/vkCreateFramebuffer),
  draws por passe; agrupar por assinatura. Passes com LOAD+STORE em RGBA16F custam banda no Mali.
- Opções do `EclipseDeferredRendererData` ainda não testadas (precisam recriar o renderer: `ScriptableRendererData`
  `isInvalidated`/`SetDirty`): `m_TransparentLayering`, `m_LightCullingMode`, `m_ShadowTransparentReceive`, `m_CharacterStencilSorting`.
- Só aceitar o que não muda a imagem visivelmente (comparar capturas com `crop.py` ampliado).

### 11.4 Medir outras cenas
- Só a biblioteca do prólogo foi medida. Pedir ao usuário saves em combate, área aberta e cidade; não sobrescrever saves.
  (Numa sessão o roteiro caiu num combate: o save dele avançou — conferir o caminho do `go-game.sh` por captura.)

### 11.5 Térmica (só com autorização explícita do usuário)
- `thermal_zone0`: `power_allocator`, `sustainable_power=685`, trips 75/85/115 °C. Subir `sustainable_power` deixaria
  clocks maiores perto de 80–85 °C, ao custo de calor/bateria. Restaurar no fim do jogo.

### 11.6 Pendências antigas
- B fechar a tela de opções (hoje Select); validar pulo de cinemática feito pelo jogo; entradas fantasmas (L2/R2);
  memória (`globalTextureMipmapLimit`); limpeza para distribuir (LEIA-ME/NOTICE herdados, `SOS_RENDER_SCALE` quebrado,
  `SOS_UI_NATIVE` descartado, `reports/session-*`, `/home/ark/shots*`, `exp-results*`). **Nunca** apagar `home/` nem o APK.
- Exibição sem GL (RGA direto da imagem Vulkan → tela): só se a GPU continuar sendo o limite e tudo o mais se esgotar.
