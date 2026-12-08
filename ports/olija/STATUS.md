# Olija — estado do port

- Atualizado em: 07/12/2026 (t38–t43: 30 fps, relógios, tempo por quadro, velocidade; patch (j) gerado, não testado)
- Objetivo: Olija (Steam, Unity 2020.3.21f1 Mono, Windows) jogável no **R36S** (dArkOS, 895 MB, 640x480).
- Rota: pmunity **android armv7** (clone `~/gk/portmaster-unity` 0962e170, anterior à remoção do armhf; `pmu` compilado em
  `~/gk/target-pmu-armhf`). Player Unity 2020.3.21f1 Mono armeabi-v7a baixado da Unity por `pmu player fetch`
  (sem doador, sem instalar editor). Build feito **no PC** (`scripts/build.sh`) e copiado pronto para o console.
- Console: R36S em **<IP do console>** (usuário ark, chave SSH). Port em `/roms/ports/olija` + `/roms/ports/Olija.sh`.
- APK em teste: sha256 `6d117394…` (Assembly-CSharp com `patch/olija-input.cs`). Original sem patch: `Olija.apk.before-input`
  (no console e em `~/gk/olija-work/olija/`).

## Engasgo na fase (07/12, t38–t39) — ver `experiments/2026-12-07-ritmo-relogios-quadros.md`
- **No console agora:** APK `e8b08f25…` (patch (i): `OLIJA_FPS`, padrão 30), ua_host `d879dc76…` (`UA_FRAME_LOG`),
  launcher com `port_clocks.py` do port Infernax de terceiros (zip em Downloads; DDR 666, GPU 520, CPU performance,
  guarda térmica, restauração conferida). Desligar: `OLIJA_FPS=0` (vsync do jogo, como antes) e/ou `OLIJA_CLOCKS=0`
  no `port.env`. Originais: `Olija.apk.t38-8d3e2abe`, `ua_host.before-flog`, `olija/Olija.sh.before-clocks`
  (aqui: `port/Olija.sh.before-clocks`).
- Fase andando (250–420 s): **t38 (30 + relógios)** 29,6 fps, p90 37,6 ms, 79 quadros > 50 ms; **t39 (antes)** 27,8 fps,
  p90 40,5 ms, 130 quadros > 50 ms. A fase nunca passou de ~28 fps sem limite (o "40–45" abaixo era outra cena).
- **Zero GC na fase**; os 6 GCs ficam na carga inicial. As travadas de troca de cena também não têm GC (hipótese descartada):
  coincidem com swap-in pesado. Metade dos quadros > 50 ms da fase traz páginas da zram; o resto coincide com
  estrangulamento térmico (~80 °C: CPU 1008 MHz em 29–55% do tempo, GPU 400 MHz).
- **Velocidade (usuário, jogando com 30 fps: "parece em 0,5x")**: o motor anda por tempo real (`MLoader.Update` → um
  `MRuntime.tick` por quadro; `getDt` = `Time.deltaTime` sem limite; Platform/Bullet/partículas/timers usam dt), mas a
  lógica dos event sheets (dados) pode somar por quadro. t40–t43 (`scripts/run-walk.sh`, 15 × 30 fps) não mediram o
  andar: o direcional injetado (`inject.py right/left`) **não move o personagem** na fase (controle na fase não validado).
  Indício de lógica por quadro: com 15 fps a sequência entre o `a` de 240 s e a entrada na fase levou ~37 s a mais
  (t40 291,7 s × t41 254,4 s; t42 283,4 × t43 249,9). Se confirmado, a ~28 fps o jogo roda a ~0,47x **também sem o limite**
  (t39 já era 27,8 fps). **usuário confirmou: "esse jogo nunca foi rápido"** — a lentidão é antiga, não veio do limite de 30.
- **Patch (j), gerado e NÃO testado (parado a pedido do usuário, 07/12):** APK `4b542f0e…` só no WSL
  (`~/gk/olija-work/olija/Olija.apk`; o `e8b08f25` do console **não** ficou guardado no WSL, pegar do console se precisar).
  `MRuntime.OlijaTick` substitui o `tick` do `MLoader.Update`: acumulador de tempo real × `OLIJA_LOGICHZ` (padrão 60) →
  1..`OLIJA_MAXSTEPS` (padrão 3) ticks por quadro desenhado, `latetick` entre eles, para se começar troca de layout, 1 passo
  durante carga; as 43 leituras de `Time.deltaTime`/`unscaledDeltaTime` do Assembly-CSharp passam por `OlijaDt/OlijaUDt`
  (divididas pelos passos, para a lógica por tempo não acelerar). Log a cada 300 quadros: `[olija-step] quadros, passos,
  ms na lógica`. `OLIJA_LOGICHZ=0` = como antes; `OLIJA_STEPPATCH=0` no patch = não insere. Riscos não verificados: custo
  da lógica (se for grande, 2–3 passos derrubam o fps), entrada "pressionado" entre passos, `Debug.Log` aparecer no log.txt.
- Medir de novo: `scripts/run-t.sh tNN "<vars>"` + `python scripts/framesum.py captures/tNN/frames.txt 250 420 33.3`.

## Travadas × JIT (06/12 noite, t35–t37) — ver `experiments/2026-12-06-jitwarm-probe.md`
- **As travadas de troca de cena (8–10 s, uma de ~30 s) não são JIT.** `UA_JIT_LOG=1` (t35) mede 2–250 ms de JIT dentro delas;
  só a 1ª carga (~75 s) tem ~2,3 s. O amostrador do t34 superestimava o JIT (nas travadas sem JIT quase não sai amostra).
- ua_host novo no console (`2e15da2a…`, original em `ua_host.before-probe`): jitwarm com **probe de `.cctor` para o Mono
  do Unity 2020.3 armv7** (`MonoVTable.initialized` no byte 0x19, conferido byte a byte) + regra de inline do Mono 6.
  Mudança local no clone `~/gk/portmaster-unity/runtime/host/jitwarm.{c,h}` (originais `*.before-olija-probe`), sem commit.
  Resultado: espera 1826 → ~225, `UA_JIT_WARM_CHECK`: 0 `.cctor` dentro do warm-up; 1ª carga 8,6 → 7,6–7,9 s. Desligar: `UA_JIT_WARM_PROBE=0`.
- `UA_JIT_WARM_THREAD=1`: sem ganho a mais (t37), não adotado. `UA_JIT_WARM_DEFER=0`: não usado (rodaria `.cctor` fora de hora).
- Uma "compilação" de 1,2–3,3 s por execução, cada vez num método diferente: é uma parada (GC/página) dentro do JIT, não custo de compilar.
- Analisador: `scripts/jitsum.py captures/tNN/log.txt`.

## Sessão de memória/desempenho (06/12 noite, t24–t34) — estado atual
- APK em teste: sha256 `8d3e2abe…` (no console; anterior `6d117394` guardado como `Olija.apk.t23-6d117394`).
- **Roda sem OOM no uso real** (t31: sem zram extra, só zram0 512 MB lzo; 420 s, entra na fase): swap até ~300/512 MB,
  MemAvailable mínimo 56 MB, fase a 40–45 fps. Imagem conferida por captura (t30/t33), não vista pelo usuário.
- Medido (mesmas condições): heap Mono vivo 410 → 253 MB, heap 480 → 368 MB; carregamento inicial ~166 → ~77 s;
  troca de layout: malloc do driver 709 → 60 MB (era ~173 KB por RenderTexture), RenderTextures 3929 → 7.
- Launcher novo `port/Olija.sh` (instalado em `/roms/ports/Olija.sh`; original `olija/Olija.sh.before-es` no console e
  `port/Olija.sh.before-es` aqui): fecha o ES por `systemd-run` e o religa ao sair (`keepes` mantém). Testado a partir do
  cgroup do ES (`scripts/es-launch-test.sh`): ES parado no jogo, de volta 5 s após fechar. **Falta copiar o bloco para
  `~/gk/ports/olija/Olija.sh` no WSL** (o `launcher.sh` regenera dali).
- Zram: zram0 512 MB `lzo` em uso (kernel sem lz4). O que fica na zram é heap frio; no perfil da fase a thread principal
  espera página só 0,1% do tempo. Zram extra por sessão não foi necessária depois das correções.
- Patches novos em `patch/olija-input.cs` (cada um com variável para desligar): (a) sem finalizadores vazios
  (MDataModelData, MSelectionList); (b) `MDataModel` List 32 → 4; (c) partículas 16384 → 1024 por tipo; (d) SolStates
  100000 → 10000; (e) LoadInit solta campos MDataModel (MLoadData + `layoutSheetPM`) — **sem efeito medido** (a árvore
  fica viva pelas camadas/instâncias, uso legítimo do motor); (f) DestroyImmediate no Texture2D intermediário;
  (g) `OlijaBake`: RenderTexture → Texture2D por `Graphics.CopyTexture` (nine-patch fora); (h) PNG por
  File.ReadAllBytes + LoadImage em vez de WWW com espera ativa — **sem ganho nas travadas** (mantido, imagem ok, 0 erros).
- Texturas: as artes do jogo são 12 mil PNGs soltos (não passam pelo passo `textures` do pmunity). Comprimir exigiria
  pré-converter para ASTC e carregar por `LoadRawTextureData`: não feito, a memória já cabe. Fontes TMP de 12 idiomas
  (~96 MB GPU + 56 MB cópias legíveis) ficam como estão: provavelmente dinâmicas, tirar readable quebraria glifos.
  `SCS_Logo`/`unity-mwu-white`/`LoadingBG` (~26 MB RGBA) seriam candidatas ao passo `textures` (lowmem_scale 0.5).
- Carregamentos: travadas de ~8–12 s por troca de cena. `UA_HITCH_TRACE` (t34) aponta JIT de métodos grandes
  (`mono_method_to_ir`) + trabalho nativo da Unity; jitwarm lista 4487, mas 1822 esperam construtores estáticos.
- Capturas e logs: `captures/t24`…`t34`.

## Último resultado (t22, 06/12)
- Carrega e chega a cenas do jogo: captura `captures/t22/shot-8.png` (295 s) mostra a introdução no porão, 640x480 cheio.
- Carregamento longo: ~150–180 s até sair da tela de loading (desserializa o `Olija.project` de 12 MB para ~385 MB de heap).
- Sem OOM em 300 s; RSS ~550–680 MB + 300–420 MB na zram (zram0 de 512 MB perto de cheia em alguns momentos).
- fps: 46–56 fora das trocas de cena; travadas de ~18 s nas trocas (texturas por layout).
- Não testado: controle (nenhuma entrada foi enviada), som (volume 0 nos testes), saves, menus, sessão longa.

## t23 (06/12, com injeção Start/A a partir de 190 s)
- Logo da Devolver e a introdução do porão aparecem (`captures/t23/grid.png`); a cena anda (personagem muda de posição).
- OOM aos ~285 s: zram0 cheia (orig 511 MB) + RSS ~610 MB. Memória ainda é o bloqueio principal.
- Próximo: zram extra por sessão (`r36s-test.sh ... 768`) e reduzir o heap de ~480 MB do projeto.

## Patches (patch/olija-input.cs, aplicado por scripts/patch-input.sh sobre Olija.apk.before-input)
Cada um tem variável para desligar e comentário com a evidência.
1. `XboxOneInput.ConfigureActiveControllers`: no Android criava controles nulos → NRE a cada quadro, preso no loading.
2. `MLoader.Awake`: `PreallocateMDMDs(2000000)` → 200000 (pool de ~160 MB; GC de 9 s → 4–5 s).
3. `MLoader.Awake`: `PreloadAllImages = false` (texturas por layout; todas = ~413 MB RGBA).
4. `MRuntime.FindEventSheetRecursiveTypes`: `SheetTypesToLoadList` sem repetições (crescia eventos×tipos; OOM ~185 s).
5. `MLoader.ContinueLoadingAudio`: não pré-carrega os 1290 efeitos (carga sob demanda; ~250 MB em 25 s → OOM).
6. `MSystem.GetStreamingAssetsFilePath` sem ramo `jar:`; `ReadAllBytes/FileExists/ReadAllText` por System.IO;
   `MAudioLoader.LoadClip` com `file://` (texturas davam 404 e tela preta).
7. `SteamFunctions` (saves no Steam Cloud) → arquivos em `persistentDataPath/steam/`; conquistas desligadas.
8. `DownloadHandlerAudioClip.compressed = true` em `LoadClip` (sem efeito medido; inofensivo).

## Hipóteses descartadas (com teste)
- Áudio como causa do OOM inicial: renomear `Files/` não mudou nada (t9); a causa era o item 4.
- `WWW` sem Dispose em `loadTexture`: já tem Dispose.
- `PreloadAllImages` como causa do OOM: t6 igual a t4.

## Próximo
1. **Velocidade (prioridade):** levar o APK `4b542f0e` (patch (j)) ao console (guardar `e8b08f25` como
   `Olija.apk.t44-e8b08f25`), rodar `scripts/run-t.sh t44 ""` e ler `[olija-step]` (passos/quadro, ms de lógica) e o fps;
   depois o usuário joga e diz se a velocidade ficou certa. Se a lógica pesar demais, testar `OLIJA_FPS=20` + 3 passos.
   Controle na fase ainda não foi validado (direcional injetado não move o personagem).
2. Separar relógios × 30 fps (t40 = `OLIJA_CLOCKS=0` só). Se o calor pesar: 30 fps com GPU 480/DDR 528 (menos calor)
   em vez do máximo. Cadência: o quadro não tem folga (mediana 32,8 ms), então `vsyncpace.so` do Infinitevania
   (`entries/unity-cadencia-30fps-kmsdrm.md`) só depois de ganhar folga.
3. Swap na fase e nas trocas de cena (GC descartado em 07/12): reduzir o RSS (fontes TMP de 12 idiomas, texturas
   `SCS_Logo`/`LoadingBG`) ou pré-decodificar PNGs; a travada de ~30 s (`Material.SetTexture`) segue sem causa.
4. Passar os blocos do ES e dos relógios para `~/gk/ports/olija/Olija.sh` (+ `port_clocks.py`); empacotar com o patch.

## RG43H — instalado no cartão (07/12/2026 noite), não testado
- Cartão do RG43H (`EASYROMS`): `ports/olija` + `Olija.sh` iguais aos do R36S (APK md5 `a3efe7b5…` = o `e8b08f25` em sha256,
  ua_host md5 `cdfc3850…`); Game_Data/lib/obb vieram do WSL (13.704 arquivos conferidos por tamanho contra o R36S).
- `port.env` do cartão: `OLIJA_FPS=0` (vsync, sem o limite de 30 do R36S, porque a lógica anda por quadro).
- `exitwatch.py` agora aceita o nome do processo (`exitwatch.py <pasta> [nome]`, padrão ua_host) — cópia em `port/exitwatch.py`.
- Próximo: usuário abrir pelo ES do RG43H; conferir imagem 1024x768, velocidade, controle, som, Select+Start.
