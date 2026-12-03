# Estado do projeto

- Atualizado em: 02/12/2026 08:00 — **PAUSADO pelo doster00** (controle do menu e New Game travado em aberto)
- Objetivo e critério de conclusão: DREDGE jogável no RG43H (imagem, som, controle, saves) com o APK do jogador em `gamedata/`.
- Projeto: pmunity worktree WSL `~/gk/pmu-main` (wild1walker/portmaster-unity origin/main 2c02e5b1) **com 3 correções locais**
  (ver abaixo); port em `~/gk/dredge/port/dredge` (port.toml: título DREDGE, porter doster00); zip `dist/dredge.zip` (8 MB, sem jogo).
  Scripts em `scripts/` (WSL `.sh` com LF; `dev-watch.sh` = observador só-leitura no aparelho; `rgb2png.py` = captura kmsgrab crua → PNG).
- Aparelho: RG43H Pro, dArkOS rg43h 1.13, `ark@$CONSOLE_IP` em 02/12 manhã (antes .1.7; Wi-Fi dorme com a tela apagada: SSH some, ping às vezes não).
- APK sha256 3c7ed00e…0e5b (repack APKVISION, só estudo). No cartão: `/roms/ports/dredge` instalado pelo setup (758 MB), APK apagado do gamedata.
- `ua_host64` no cartão: `f551cdf5…` (correções 1+2+3); `.fix2` = `c3c1a1b2…`, `.fix1` = `819dc9c0…`, `.orig` = `a591d3fd…`.
- Estado do cartão ao pausar: `port.env` com `export UA_PAD_NAME="Microsoft X-Box 360 pad"` (original `port.env.orig`);
  saves e `dredge-settings.bin(.bak)` **movidos** para `/roms/ports/dredge/saves-teste-0212/` (teste; o jogo abre "do zero").
  Nenhuma probe/perf ativa; ES rodando, volume 30%.

## Resultado (01–02/12/2026)
- `apkport plan`: ready. `pmu port check/new/package` ok. `pmu` aarch64 (QEMU, ~1h) e x86 nativo (`~/gk/target-pmu-host`, 4 min).
- Setup pelo menu Ports: ok em segundos. **Lançar pelo SSH trava o patcher LÖVE (pageflip -16)**: abrir sempre pelo menu.
- 1ª abertura: SIGSEGV em `so_loader.c` (memset numa página PROT_NONE) ao carregar `libAdaptivePerformanceAndroid.so`:
  segmento LOAD só de `.bss` (filesz 0) não era mapeado. **Correção 1** em `runtime/loader/so_loader.c` (`.orig` ao lado):
  páginas anônimas novas quando filesz 0 e a página não é do segmento anterior.
- 2ª abertura (com correção 1): rodada de aprendizado do pmunity (90 s, RSS ~465 MB) e depois o jogo: GameManager.Awake,
  **tela de carregamento "DREDGING THE DEPTHS" desenhada a 31 fps, 1024x768**, RSS 456 MB (`captures/now1.png`). Trava no carregamento.
- Causa do carregamento infinito: `PlayGames.getGamesSignInClient` chamado por AndroidJavaClass com assinatura
  `(Lcom.unity3d.player.UnityPlayerActivity;)Ljava/lang/Object;` (nome com **pontos**); o `fj_method_compatible` do fakejni
  não reconhece a classe com pontos → UNIMPLEMENTED → C# espera o login para sempre. **Correção 2** em
  `runtime/jni/fakejni.c` (`.orig` ao lado): pontos = barras em `type_fit`/`type_is_sub`. Compilado 02/12 00:18
  (739 s): `build/ua_host64-fix2` sha256 `c3c1a1b2b2a081473126a403f5799584c1bc42daaa8e62e2c5049673d3411053`
  (+ `.debug`). Instalado 02/12 05:08.
- Patch das duas correções sobre 2c02e5b1: `src/pmunity-dredge-fixes.patch`. Lição geral:
  `D:/Projetos/claude/port-knowledge/entries/pmunity-apk-loader-bss-e-assinaturas.md`.

- 3ª abertura (fix2, 02/12 05:09, pelo menu): nova rodada de aprendizado (90 s, binário mudou) e jogo às 05:11.
  **Correção 2 confirmada**: log mostra `Play Games: a sign-in client made: its sign-in fails` e o C# recebe
  `[GoogleSignInStrategy] PlayGamesPlatform Authenticate Status: InternalError`. **Mas o carregamento continua preso**:
  30,0 fps estáveis, RSS ~450 MB por 4 min, thread `Loading.Preload` parada (172 ticks o tempo todo), nenhuma linha nova
  depois do status. Não aparece `TrySignInAsync Reached End` nem `Call Manual Authenticate` (strings existem no metadata).
  Captura `captures/fix2-a.png` (mesma tela "DREDGING THE DEPTHS"). Hipótese: o C# do `TrySignInAsync` espera outra coisa
  depois do callback (ex.: Task de OnSuccess/OnFailureListener do gms, `Class.isArray` não implementado = false) ou lança
  exceção engolida no async.
- global-metadata.dat v31 sem criptografia. Il2CppDumper 6.7.46 (net7, `DOTNET_ROLL_FORWARD=Major` no .NET 11) rodado
  pelo doster00 (o classificador de permissões bloqueia o Claude de executá-lo).
- **Causa do travamento após o login** (desmontagem de `GoogleSignInStrategy.<TrySignInAsync>d__5.MoveNext` @0x15629D4):
  depois de `while(!authenticationComplete) await …`, se `_signInStatus == 1` (InternalError) o jogo faz
  `throw new Exception("GoogleSignInStrategy - Internal Error")` dentro do async (engolida, `onSignInComplete` nunca é
  chamado); com Canceled (2) escreve "Reached End" e segue. O fakejni dava Task **falhada** em `isAuthenticated`
  (GPGS → InternalError). **Correção 3** em `runtime/jni/up_services.c` (`.orig` ao lado, script `scripts/fix3-pgok.py`):
  Tasks com `res` e sem `ex` são bem-sucedidas (`isSuccessful`, `getResult`, `addOnSuccessListener` → `onSuccess`);
  `isAuthenticated`/`signIn` do Play Games dão Task bem-sucedida com `AuthenticationResult.isAuthenticated()=false`
  (como celular com Play Games sem conta → Canceled). Build: `build/ua_host64-fix3`.

- 4ª abertura (fix3, 02/12 06:4x, pelo menu): `ua_host64` sha256 `f551cdf5…` (fix2 guardado como `ua_host64.fix2`).
  Log: `Authenticate Status: Canceled` → `TrySignInAsync Reached End` → Play Billing (BILLING_UNAVAILABLE) → cena
  `LM_Town`/`LittleMarrow`. **Menu principal na tela** (`captures/fix3-a.png`: New Game / Settings / Credits / Store,
  v1.5.18): **14,3 fps estáveis, RSS 825 MB** (na rodada de aprendizado 13,4 fps / 850 MB; o menu já aparece nela).
  **Controle não responde** e **Select+Start não fecha** (fechado por SSH). Causa provável: o jogo usa **InControl**,
  que só aceita pads cujo nome bate com um perfil Android (`Xbox360AndroidUnityProfile` etc.); o ua_host anuncia
  `rk3562-joystick`.

- 5ª+ aberturas (02/12 07:0x–07:55), mesmo binário fix3:
  - **Controle 1ª vez:** com `UA_PAD_NAME="Microsoft X-Box 360 pad"` o doster00 navegou e escolheu **New Game** (funcionou).
  - **New Game trava na tela de carregamento** (60 fps, 700 MB, `Loading.Preload` parada, nenhum `MoveNext` do jogo
    nem `WaitUntil/WaitWhile` ativo). Gravação com 540 uprobes (`perf probe` nos métodos de TitleController, SaveSlot*,
    SaveManager, Android/WindowsSaveStrategy, SceneLoader, LoadingScreen, GameManager, DataLoader, ItemManager + 184
    `MoveNext`): sequência `SaveSlotWindow.OnSlotSelected → SceneLoader.LoadGameFromTitle → LoadingScreen → SaveManager.LoadLast
    → CreateSaveData → SaveGameFile → AndroidSaveStrategy.SaveData → (sem login) WindowsSaveStrategy.SaveData →
    <SaveData>b__0 → FileStreamCopy` (**1 de 3 cópias**) e depois só `GameManager.Update`. O callback
    `LoadGameFromTitle.b__1` (→ `LoadGameScene`) nunca roda. `WindowsSaveStrategy.SaveData` tem catch com
    `EditorLogError` + `UIController.ShowNotification` (aviso escondido sob o loading). O save foi escrito
    (`saves/dredge-saveN.bin` + `.bak`, 18.196 B) e `dredge-settings.bin`. **Hipótese:** exceção de IO após a 1ª
    `FileStreamCopy` (File.Exists/2ª cópia; il2cpp FileStream/exFAT?) — **não confirmada** (gravação de exceções foi
    feita numa abertura em que não se chegou ao New Game).
  - **Controle parou nas aberturas seguintes**: `UA_INPUT_LOG=1` mostra d-pad/A/B/Start/Select/analógico entregues à Unity
    (`-> 1`); uprobes: InControl `UnityInputDeviceManager.DetectJoystickDevice → AttachDevice`, `InputManager.AttachDevice`
    x2 e `set_ActiveDevice` no 1º aperto; `UnityInputDevice.Update` e `DredgeInputManager.Update` a cada quadro. Mesmo
    assim o menu não navega nem confirma; Select+Start abre "Are you sure you want to exit?" (`captures/ctl-b.png`) mas A
    não confirma. Tirar saves e depois também `dredge-settings.bin` **não** resolveu. Nenhum botão aparece destacado no menu.
  - Exceções gravadas no título (ctor probes com mensagem): `NullReferenceException` x2 (Localization SmartFormat cctor) e
    **Firebase**: `ApplicationException("registrar != nullptr")` x3 → `TypeInitializationException` (~40 s): o fakejni não
    implementa `com/google/firebase/platforminfo/GlobalLibraryVersionRegistrar.getInstance` (UNIMPLEMENTED no log). Já
    acontecia na abertura em que o controle funcionou.
  - Frame no título com saves: 14–18 fps; carregamento 60 fps.

## Próximo teste (ao retomar)
0. **Teste PlayerPrefs, 02/12:** movido `data/shared_prefs/com.BlackSaltGames.DREDGE.v2.playerprefs.prefs` para o sufixo `.before-control-test` (original preservado, 329 bytes). doster00 confirmou que o controle funcionou no menu; depois relatou loading preso. O jogo recriou o PlayerPrefs (329 bytes); `ua_host64` PID 85834 vivo, log a ~50,7 fps e RSS 693 MB no loading. Isso associa o estado anterior das preferências ao sintoma, mas ainda não identifica a chave nem prova estabilidade entre aberturas. Não se sabe ainda se este loading é exatamente o mesmo caminho de New Game anterior. Próximo: capturar exceções e FileStreamCopy durante uma nova tentativa, com `rec2.sh` preparado antes de selecioná-la.
1. **Controle**: comparar a abertura que funcionou (log `[fj] … UNIMPLEMENTED`/[input] daquela vez não guardado) com as
   atuais. Suspeitas: (a) foco/seleção de UI (EventSystem sem `selectedGameObject`; InControlInputModule vs. modo
   ponteiro — `Fake Absolute Mouse`/`PointerIcon.create` UNIMPLEMENTED); (b) estado persistido em `shared_prefs/
   com.BlackSaltGames.DREDGE.v2.playerprefs.prefs` (329 B, reescrito a cada abertura) — testar movendo-o também;
   (c) as ações do `DredgePlayerActionSet` lendo bindings que mudaram. Probes úteis: `InControl.PlayerAction.get_WasPressed`,
   `DredgeInputManager.GetActiveActionSet`, `UnityEngine.EventSystems.EventSystem.SetSelectedGameObject`.
2. **New Game**: gravar com probes nos construtores de exceção + `FileStreamCopy` (args) + `ShowNotification` **durante**
   o New Game (script `/tmp/rec2.sh`-like; ver `scripts/` desta sessão) para ver a exceção e o caminho do arquivo.
3. Implementar `GlobalLibraryVersionRegistrar` no fakejni (Firebase) se a Firebase bloquear algo.
4. Teste unitário `runtime/jni/test/test_unityplayer.c` (bloco Play Games v2) ainda espera Task falhada: atualizar.
5. Correções 1–3 são bugs gerais do pmunity: oferecer ao upstream (sem push sem o doster00). Patch: `src/pmunity-dredge-fixes.patch`.
6. Restaurar saves/settings de `saves-teste-0212/` se quiser voltar ao estado anterior.

## Ferramentas desta investigação
- Dump: Il2CppDumper 6.7.46 no scratchpad (`dump.cs`, `script.json`); desmontagem: `scripts/wsl-disasm.sh`,
  `scripts/wsl-disasm-many.sh` (llvm-objdump no WSL) + nomes dos `bl` pelo `script.json`.
- Em tempo real no RG43H: `perf probe -x lib/libil2cpp.so -a 0x<RVA>` (uprobes funcionam; RVA = offset do arquivo),
  `perf stat -e 'probe_libil2cpp:*' -p <pid>` para contar, `perf record` + `perf script -F time,event` para sequência;
  argumentos de string: `m0=+20(%x1):x64 …` (UTF-16 a partir de +0x14). Muitas probes (540) deixam o jogo lento.
  **Sempre** `perf probe -d 'probe_libil2cpp:*'` no fim (um `pkill` no script deixou probes instaladas uma vez).

## Validação
local ✔ / aparelho: menu principal ✔ (14,3 fps) / controle: funcionou 1 vez com UA_PAD_NAME, depois o menu ignora (entrada chega ao InControl) ✘ / New Game trava após gravar o save ✘ / áudio: —

## Limitações
Sem Play Games, Firebase (cctor falha: GlobalLibraryVersionRegistrar), EOS (Epic), compras. Select+Start não fecha o jogo. MSAA 2x pedido pelo jogo cai para 1. `UA_DISPLAY_SRGB` sugerido pelo log (cor linear) não testado.
