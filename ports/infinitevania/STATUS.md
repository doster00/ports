# Estado do projeto

- Atualizado em: 30/11/2026
- Objetivo e critério de conclusão: Infinitevania jogável (imagem, som, controle, save) no RG43H, com zip sem dados do jogo.
- Projeto: pmunity 0962e17 no WSL (`~/gk/portmaster-unity`, ramo local `ssbo-frag` com alterações de outra sessão:
  NÃO mexer; o upstream já tem commits novos, não puxados), pmu host `~/gk/target-pmu-host/release/pmu` (o mesmo do Raider Kid).
- Aparelho: RG43H Pro 2 GB, dArkOS 1.13 nosso.
- Backend: pmunity rota `android` (player Unity Mono armv7 + doador `donor-2022.3.62f3-mono-armv7.apk`).
- Análise (30/11, `port-check.txt`): Unity 2022.3.62f3 Mono .NET 4.x, D3D11, 12 cenas, linear, URP 2D, Input System
  (asmpatch `inputsystem-android`), `Mouse.current` sem checagem de nulo → `UA_POINTER=1`, 5 VideoPlayers VP8,
  TMP_InputField (teclado na tela), StreamingAssets lidos por System.IO (`streaming_assets = "both"`).
  Dados 2,7 GB; **texturas sem compressão 2,8 GB** (RGBA32 2017 MB + RGB24 240 MB; `sharedassets3.assets.resS` 1,6 GB)
  → passo `textures` (ASTC) obrigatório; talvez `scale`/`block 6x6` se a RAM não bastar. Setup precisa de 2–3× 2,7 GB livres.
  Plugins: `fmodstudio.dll` **FMOD 2.02.04** (versão do recurso do DLL), `resonanceaudio.dll`, Burst (cai para código
  gerenciado), Steamworks (stub). O player FMOD do pmunity só lê banks 1.10 → **som só com FMOD Engine 2.02.04 Android**
  (`fmodstudioapi20204android.tar.gz`, conta fmod.com; não está no PC). Sem ele o jogo roda mudo.
- Doador: Unity Hub não está instalado; editor 2022.3.62f3 (changeset 96770f904ca7) + Android Support + JDK 11 baixados
  da API pública da Unity em `donors/dl/`, extração com 7-Zip; projeto em `donors/projeto` (Assets upstream sem alteração).
- 30/11: **doador gerado** `donors/donor-2022.3.62f3-mono-armv7.apk` (sha256 b8b69d4f…; receita e armadilhas em
  `donors/receita/LEIA.md`). `scripts/package.sh` (WSL) → `~/gk/ports/infinitevania` → `dist/infinitevania.zip`
  (33,1 MB, sha256 c63f5fe6…, sem dados do jogo nem FMOD). port.toml: steps shaders/settings/audio/quality/**textures**
  (ASTC 4x4, escala 1), `streaming_assets = "both"`, asmpatch auto, `UA_POINTER=1`, `UA_DISPLAY_SRGB=1`,
  hook `post_install` (FMOD 2.02.04 de `gamedata/fmodstudioapi20204android.tar.gz`), exitwatch.py, `</dev/null` no ua_host.
- 30/11: zip extraído no cartão do RG43H (H:, EASYROMS) e jogo copiado em `ports/infinitevania/gamedata/`
  (258 arquivos, 2,7 GB; sem BurstDebugInformation; cmp ok nos maiores). RG43H fora da rede no momento. FMOD: `fmodstudioapi20204android.tar.gz` (revision.txt: 2.02.04 build 121702 = build do
  fmodstudio.dll do jogo; gzip íntegro) copiado em `gamedata/` antes do 1º setup (hook deve dizer "FMOD libraries installed").
- Próximo: no RG43H, Ports → Infinitevania (1ª execução = setup; texturas 2,8 GB no A53 devem demorar) → ler
  `ports/infinitevania/log.txt` e `patchlog.txt` (RSS, fps, erros de shader HLSLcc em URP 2D).
- 30/11: **setup rodou e o jogo abre no RG43H** (log.txt): FMOD 2.02.04 Android carregado (lib/, banks em assets/),
  35 fps nas primeiras medições, RSS 334–356 MB, pad `rk3562-joystick` registrado. doster00: cursor na tela e controle
  "não identificado" = modo ponteiro tomando lstick/dpad/A/B. Correção no `port.env` do cartão (original em
  `port.env.orig`) e no package.sh: `UA_POINTER_MOVE=none`, `UA_POINTER_BUTTONS=none`, `UA_POINTER_CURSOR=0`
  (mouse virtual mantido só para `Mouse.current`). Falta o doster00 testar.
- 30/11: controles ok com o ajuste acima, mas parado em "Pressione Qualquer Botão" (captura `captures/shot-1-travado.png`,
  60 fps, sem exceções). Causa: `WarningsPanel.PressAnyButton` vem de ações do PlayerInput com bindings só de pads
  específicos (`<DualShockGamepad>`, `<XInputController>`, `<SwitchProControllerHID>` em globalgamemanagers.assets); o pad
  do ua_host é Gamepad Android genérico (vira XInputController só com vendor 0x045E). O "script ausente" do
  'wanings panel' já é nulo nos dados do PC (não é a causa). Correção: `src/iv-anybutton.cs` (Cecil, `dotnet run`):
  Gamepad.current A/B/X/Y/Start no início de `WarningsPanel.Update` faz o mesmo que PressAnyButton (+ trava ivLoaded).
  Aplicado SÓ no APK do cartão com `scripts/apkrepl.py` (DLL original = Steam, sha 74393f0e…; nova 6445a80d…;
  backup `/roms/ports/infinitevania/.Infinitevania.apk.before-anybutton`). Falta: teste do doster00; e levar o patch
  para o setup (assembly_patches/hook, sem distribuir DLL do jogo) antes de refazer o zip.
- 30/11: doster00 passou dos avisos com o patch anybutton. "Frameskip" = fase a 13–14 fps (1024x768, luzes on).
  Medições (UA_GPU_IDLE=5, UA_PROF=500 no port.env do cartão; original em `port.env.before-perf`):
  1024x768 luzes on: GPU ocupada ~90% (77 passadas/quadro, iluminação 2D do URP), GPU já 900 MHz performance.
  768x576 luzes on: 14–17 fps — a opção Resolução do jogo grava `Screenmanager Resolution` nas PlayerPrefs e o Unity
  desenhava nela por cima do UA_RENDER_SIZE ("falling back to software scaling (blit)"); o doster00 escolheu 4K e 854x480 no
  menu (tela gigante) → port.env agora apaga essas chaves a cada abertura. 768x576 sem luzes/névoa: 25–30 fps.
  640x480 sem luzes/névoa/partículas, vsync off: 28–34 fps, GPU ociosa ~30%, UnityMain 82% ocupado (CPU).
  Perfil (`captures/prof-640-semluz.txt`): ~13% do UnityMain em FindObjectsOfType(All): `SubtitleSizeManager.Update`
  (varre todos os TMP_Text a cada 0,5 s) e `PerformanceLightsSettings.CacheLights` (Light2D a cada 1 s, só com luzes off).
  Patch `src/iv-perf.cs` (sobre a DLL do anybutton; `build/wpatch/out2`, sha 866598a9…): legendas sem varredura
  periódica no tamanho Normal; luzes 1 s → 5 s. Instalado no APK do cartão (apkrepl a partir de
  `.Infinitevania.apk.before-anybutton`). Opções do jogo (PlayerPrefs): performanceLights/Fog/Particles, vSync,
  crtFilter, GameTextSize.
- 30/11 tarde: 640x480 → 768x576 aprovado pelo doster00 ("melhor a imagem e constante"); `UA_FRAME_RATE=30`.
  `UA_GL_TRACE` (fase, sem luzes): 39 passadas = 2 câmeras, cada uma com bloom URP (17 passadas); a 1ª com `draws 0`.
  UnityPy (`scripts/find-cameras.py`, `inspect-camera.py`, `camera-tags.sh`): level3–7 têm "Game Camera (1)" (prof. -2,
  sem tag, CinemachineBrain off, parada em 239,51) além da "Game Camera" (tag MainCamera). Desligada por patch →
  20 passadas, GPU ~25 ms (glFinish) contra 30–37. `ForestAtmosphereFog2D` não obedece à opção Névoa (~4% UnityMain).
  Patch unificado `patch/ivpatch` (substitui `src/iv-*.cs`): anybutton, subtitles, lights 5 s, resolution (botões
  sem efeito), spare-camera (OnSceneLoaded + PlayerController.Start; o 1º teste só no sceneLoaded não pegou), fog.
  Binário linux-arm64 autocontido; no console gera a mesma DLL do PC (sha 5f22ee56…, instalada no APK do cartão).
- 30/11: stutter com folga (UnityMain 52%, render 38%): swaps a cada 20–36 ms (`scripts/swap-hist.py
  captures/prof-camfix.txt`). `UA_SWAP_INTERVAL=2` aceito e ignorado pelo SDL KMSDRM. Correção `patch/vsyncpace`
  (LD_PRELOAD de `SDL_GL_SwapWindow` só no ua_host, espera vblank DRM: 2 refreshes por quadro): 30,0 fps, ~2 atrasos
  em 300 quadros; doster00: "ficou bem melhor". Entrada `port-knowledge/entries/unity-cadencia-30fps-kmsdrm.md`.
- 30/11: **zip novo** `dist/infinitevania.zip` (38,7 MB, sha256 bc8bb312…, porter doster00; sem dados do jogo/FMOD): [runtime]
  `UA_FRAME_RATE=30`; [runtime_low] `UA_RENDER_SIZE=768x576`, `UA_PREFS_DEFAULTS` luzes/névoa/partículas 0;
  `files.assembly_patches` = `setup/files/ivpatch` (ivpatch do zip testado no console: DLL idêntica); `vsyncpace.so`
  + launcher com LD_PRELOAD só no ua_host. **Setup completo a partir do zip não rodado** (asmpatch roda depois do
  ivpatch nesse fluxo; no cartão o APK foi patchado à mão).
- Cartão do RG43H (estado manual, equivalente ao zip): APK com DLL 5f22ee56…, `vsyncpace.so`, launcher com LD_PRELOAD
  (original `.Infinitevania.sh.before-vsyncpace`), `port.env` com 768x576 + 30 fps + apagar Screenmanager (backups
  `port.env.before-*`). Consumo na fase: ~4,1 W (1,1 A a 3,73 V), SoC ~81 °C, RAM do jogo ~900 MB.
- R36S: inviável (RAM ~900 MB do jogo contra 895 MB do aparelho; GPU G31 e A35 mais fracos).
- Pendente: setup do zip do zero; quedas pontuais (19–22 fps) num trecho pesado não investigadas;
  `FindObjectOfType` contínuo (~5% do UnityMain) sem chamador identificado; saves não conferidos.
- Validação: local sim / aparelho sim (fase a 30 fps cadenciados) / visual sim (doster00) / controle sim (doster00 jogou) /
  áudio: FMOD carrega, doster00 não comentou / saves não conferidos / zip: setup completo não testado.
