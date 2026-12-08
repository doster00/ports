# Estado do projeto — Tails of Iron (GOG PC)

- Atualizado em: 08/12/2026 (madrugada, usuário dormindo; trabalho autônomo)
- Objetivo: versão **PC** (pedido do usuário; NÃO usar o NSZ de Switch de Downloads) jogável no **R36S** (<IP do console>).
- Origem: `<Downloads>/Tails_of_Iron_1.52_gog_(87781)_win_gog` (GOG 1.52; DLC Crimson Knight à parte, não usada).
  Extraído com innoextract em `gamedata-src/` (NÃO distribuir).
- Engine: Unity **2020.3.7f1 Mono**, Windows x86, D3D11, URP, FMOD Studio **2.01.05**, Input Manager legado + XInputDotNetPure,
  HidLibrary (DS4), HIDapi (Pro Controller), Steamworks.NET, 217 asset bundles. `experiments/port-check.txt`.
- Rota: pmunity `android` armv7. `pmu` = `~/gk/portmaster-unity/tools/port/out/pmu/pmu` (0962e170).
- Doador: `donors/donor-2020.3.7f1-mono-armv7.apk` sha256 5646037a…; editor 2020.3.7f1 em `D:/Unity/2020.3.7f1`
  (instaladores diretos, changeset dd97f2c94397); SDK/NDK/JDK do 2020.3.34f1 do Hub. Projeto em `donors/projeto`.
- FMOD: libs Android 2.01.07 (UnderMine) soltas em `gamedata/` → hook copia para `lib/`. Log: "an ARM build is in lib/: used".

## Correções do port (todas no pacote, `package.sh`)
| Sintoma | Causa | Correção |
|---|---|---|
| tela preta, `Unable to open archive .../AssetBundles/Android/Android` | pasta de bundles pelo nome da plataforma | hook `post_install`: `WindowsPlayer/` → `Android/` + cópia do manifesto |
| tela preta, `DllNotFoundException: XInputInterface` no BootStrapper | XInputDotNetPure | `xinputstub/xinputstub.c` → `libXInputInterface.so`: lê o pad por evdev e entrega como Xbox (o jogo entra em XboxPC) |
| tela preta, `DllNotFoundException: hid.dll` (HidLibrary.BusDevice) | detecção de DS4 | `xinputstub/winhidstub.c` → `libhid.so` + `libsetupapi.so` (nenhum dispositivo) |
| `IOException ... obb` em `SaveDataManagerBase.InitializePCSaveData` | saves em `dataPath/Resources/SaveFiles` | `data_path = true` (asmpatch data-path). Antes testado com patch Cecil (`cecilpatch/`, não vai no pacote) |
| carregamento do 1º nível: 0,1–3 fps, zram 500/512 MB, morre aos 377 s / OOM aos 243 s | 3,6 GB DXT5 → ASTC | `[convert.textures] lowmem_scale = 0.5` + `lowmem_block = [6, 6]` (texturas 4590 → 432 MB) |
| ainda sem RAM no 1º nível | 1 GB, zram0 de 512 MB | launcher (`launcher-patch.py`): ES fechado por systemd-run, zram extra de 512 MB por sessão (hot_add, ≤1126 MB), page-cluster 0, swappiness 100, `port_clocks`, `MALLOC_ARENA_MAX=2`; `ti_restore` desfaz tudo (testado) |
| tela de carregamento do jogo novo para sempre | vídeo dentro de bundle LZ4 (`could not translate archive`) | `tools/bundleunpack.py` regrava `bootflowassets` e `loadingassets` sem compressão (hook) |
| 13 fps, GPU 73 ms (Mali 84–89 %) | pipeline URP de Windows: luz 2D em 1,0 da tela, LUT 32 | `tools/urptweak.py` no hook: luz 0,15 (valor das versões Switch/PS4/XOne do mesmo build), LUT 16, render scale `TI_RENDER_SCALE` (padrão 0,75) → **~19 fps**, GPU 47–57 ms |
| Steam: `BIsDlcInstalled` lança InvalidOperation | Steamworks sem cliente | não fatal (só a lista de DLC) |

## Medido no R36S (08/12/2026, pacote atual aplicado à mão no aparelho)
- Idioma → logo → menu → slot (down, up, A) → modo → confirmação (2 toques) → vídeo → quarto do Redgi (gameplay).
- Gameplay estável 5+ min: RSS ~315 MB + swap ~495 MB, GPU 193 MB, ~110 MB livres. 18–19 fps (luz 0,15 + LUT 16 + escala 0,75);
  13 fps sem urptweak, 16 só com a luz. Guarda térmica baixa a GPU para 400 MHz a ~82 °C.
- Imagem a 0,75: aceitável (capturas `shot.req`, r22/r23 da sessão).
- Movimento: direcional injetado (BTN_DPAD_RIGHT 4 s, 274 s) **não moveu** o Redgi; stub abriu event2 e o A navega os menus.
  Não distinguido: cena ainda presa na narração × jogo ignora o direcional. Testar com o controle físico (analógico e direcional).

## Lentidão e "frameskip" (08/12/2026, manhã; usuário jogou e relatou)
Medido no R36S, quarto do Redgi, ES fechado, `prof-1.txt` (UA_PROF 500 Hz) + `top -H` + mali `utilisation`:
- Log da partida do usuário: ~20 fps, quadros alternando 50/67 ms (25–40% acima de 50 ms) + travadas de 150–600 ms
  nas transições. Isso é o "frameskip": ritmo irregular, não quadro pulado.
- **Limitado pela CPU, não pela GPU:** UnityMain 83% de um núcleo, render thread 68%, GPU só 30–40% de uso.
  Escala 0,6 em vez de 0,75 = mesmo fps (revertido para 0,75). A thread principal fica espalhada: Animator/Director ~20%,
  URP (câmeras, Submit) ~15–20%, Canvas da UI ~10%, Physics2D ~4%, espera por jobs/present ~25%. Nenhum ponto único.
- **Térmico:** o kernel tem trip passivo a 70 °C e o jogo roda a 75–83 °C → CPU em 1008 MHz 85% do tempo.
  O `port_clocks.py` (cópia idêntica à do Infernax) nunca sobe a CPU no R36S (lista 1368 MHz, a condição `top <= 1296000`
  falha). Corrigido para 1296 + retomada após a guarda e GPU 400 MHz: **mesmo fps (18)** e mais calor → REVERTIDO; fica o
  comportamento do Infernax (GPU 520 fixa, recua a 82 °C; CPU 1008).
- `port.env` só faz `source`: variável nova precisa de `export`.
- Ritmo: `export UA_FRAME_RATE=20` → 18–19 fps, ainda 50/67 ms; `export UA_FRAME_RATE=15` → 15,0–15,3 fps, 65–66 ms médios,
  p99 ~100 ms (ritmo constante). **No cartão agora: 15.** Falta o usuário comparar visualmente 15 × padrão (apagar a linha).
- Próximo, se quiser mais fps: reduzir trabalho da CPU do jogo (Animator culling, Canvas da HUD, câmeras URP) por patch
  de assembly — sem garantia; o teto térmico continua.

### O que pesa na CPU (08/12/2026, tarde) — hipóteses testadas, nenhuma deu ganho
- Perfil da UnityMain (`prof-1.txt`, símbolos de `D:/Unity/2020.3.7f1/.../armeabi-v7a/libunity.sym.so` via `nm -C`):
  render/URP em C# ~50% (câmeras, Submit, setup por quadro), Animator/Director ~21%, scripts ~7%, Transform ~7%,
  Physics2D ~6%, Canvas da UI ~4%. Job Workers ~9% cada (ociosos): o peso é código C# que o Unity só roda na thread principal.
- **O fps depende do estado do jogo:** com a mesma navegação, algumas sessões ficam em 18,5 e outras em 21–22 fps desde o
  começo do gameplay. Comparar só dentro da mesma sessão ou com controle repetido.
- Animators sempre ativos (29–41, culling 0; 25 de menus escondidos: IngredientSlot, ActiveIcon, Button): desligados por
  `UA_DUMP_ANIM_OFF` → sem ganho (17,6 × controle 18,5). Flask+SaveIcon: 21 antes e depois. Descartado.
- Câmera `LetterBoxBackgroundCamera` (AspectRatioControlBase cria se a tela não é 16:9 ou o tamanho de tela < 100%; o save
  tinha 0,9 → jogo em 576x324): `UA_ASPECT=16:9` + save com 640x360 e escala 1,0 (XOR 129 em `PlayerSettings.JSON`) → uma câmera só,
  16–18 fps, sem ganho. Revertido (original em `PlayerSettings.JSON.before-aspect` no cartão).
- Outra thread: Physics2D (único sistema paralelizável por opção do Unity) é ~6% da UnityMain; ganho máximo teórico ~3%.
- Estado no cartão: igual ao de antes (linha UA_FRAME_RATE removida a pedido do usuário; sem limite, 18–22 fps).

## Validação
local: zip sem dados do jogo (`tailsofiron.zip`, com urptweak) / aparelho: menus + gameplay / visual: capturas, **falta usuário ver** /
áudio: FMOD ARM carregado, volume 0, não ouvido / controle: menus por injeção, **movimento não confirmado** / saves: settings gravado /
instalação do zero do zip atual: **não feita** (as correções foram aplicadas à mão no cartão; o setup consome `TOI_Data`)

## Próximo
1. usuário: abrir pelo ES, jogar o 1º nível com o controle físico (andar, atacar), ouvir som com FMOD.
2. Se não andar: log do `[xinputstub]` + `TI_XINPUT_SWAP`; ver se o jogo lê o analógico (ABS_X) ou o direcional.
3. Instalação do zero com o zip atual (reenviar `TOI_Data`).
