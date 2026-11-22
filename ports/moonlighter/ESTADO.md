# Moonlighter (GOG Linux) via portmaster-unity — estado em 19/11/2026

Mesmo fluxo do Graveyard Keeper (`D:\Projetos\ports\graveyard-keeper\ESTADO.md`). Nada testado no aparelho.

## Feito

1. **Extração** (Python zipfile, `data/noarch/game/*` do instalador Between Dimensions = jogo + DLC):
   `gog\Moonlighter\` (296 arquivos, dados 1186 MB). Assembly-CSharp.dll 3.841.536 bytes,
   sha256 `b433d54f26076ec5eadb6e75e64fd46665307a2c8cc38a94b44cc4fcd1a41bfe`.
2. **port check** (`check.sh`, rodado no WSL com `~/gk/portmaster-unity` + venv `~/gk/venv`): saída completa em
   `port-check.txt`, exit 0.

## O que o port check disse

- Unity 2019.2.20f1, Mono .NET 4.x, shaders de glcore (116 nos bundles).
- **Rota recomendada `android`** (player armv7 Mono). Também cabem il2cpp-arm64, mono-arm64 e box64.
- Doador: **`donor-2019.2.20f1-mono-armv7.apk`** (`tools/donor/build.sh <editor 2019.2.20f1> MonoArmv7 <dir>`).
- Entrada: InControl (pad mapeado, `UA_DPAD_STICK=auto,both`) + navegação de UI. Sem Rewired.
- **Texturas: 5364 MB sem compressão**. São 530 MB nos dados principais e 4547 MB nos 17 bundles de StreamingAssets (83 MB
  no disco, comprimidos). O passo `textures` (ASTC 4x4) é obrigatório e deixa cerca de 1/4. Muito mais que no GK (1028 MB);
  a memória depende de quantos bundles uma cena carrega ao mesmo tempo. Medir.
- StreamingAssets lidos por System.IO → `android_data.streaming_assets = "both"` (+ asmpatch streaming-assets).
- dataPath usado (DLC: `EditorDLCController`/`EpicStoreDLCController.GetDLCFolderPath`) → `android_data.data_path = true`.
- Vídeo: 5 VideoPlayers H.264 (decodificação embutida).
- Plugins: `libsteam_api` → stub do runtime. **`libCSteamworks.so` não tem stub**; ver se o código chama
  (provável que só no caminho Steam; a build GOG deve usar `DRMFree*`). P/Invoke de DigitalSunGamesNativePlugin,
  Logitech*, Sony*: precisam de stub ou de não serem chamados (verificar com asmpatch/decompilação).
- Setup no aparelho precisa de 2–3x 1214 MB livres.

3. **Doador** `donors\donor-2019.2.20f1-mono-armv7.apk` (16,6 MB, sha256 `1054e51a…aecd73`), editor 2019.2.20f1 instalado
   pelo Bruno. Projeto em `donors\projeto\`, receita em `donors\receita\`. Diferenças em relação ao GK: no 2019.2 o
   `ApiCompatibilityLevel.NET_2_0` é o perfil .NET 3.5 removido ("Assembly mscorlib ... not allowed") → trocado por
   `NET_Standard_2_0`; manifest mínimo (ugui + módulos). O Unity reescreve o manifest padrão na 1ª abertura: regravar.
4. **Port**: WSL `~/gk/ports/moonlighter` (`port.toml.orig` = original). Mudanças: porter, gêneros, loja GOG,
   publisher/data, `steps += textures`, `data_path = true`, **`asmpatch = "auto"`** (o gerador pôs "off", e sem ele os
   patches streaming-assets/data-path não entram). Scripts: `portnew.sh`, `toml.sh`, `package.sh` (CRLF: rodar com
   `tr -d '\r'`). Pacote: `PMU_DIR=~/gk/portmaster-unity/tools/port/out/pmu` (pmu local do GK, licenças só p/ teste).
5. **Zip** `moonlighter.zip` (28 MB, sem arquivos do jogo) instalado em **H:\ports do cartão do RG43H**
   (`rk3562-rg43h.dtb`), com o instalador `moonlighter_between_dimensions_1_14_38_48229.sh` em `gamedata/` (hash conferido).

## 1º teste (19/11, RG43H)

Bruno: "roda até que bem", mas HUD bagunçada e tela cortando. Pediu 16:9 forçado com bordas pretas →
`UA_ASPECT = "16:9"` adicionado ao `[runtime]` do port.toml (WSL; zip ainda não regerado). No cartão: falta pôr
`export UA_ASPECT=16:9` no `ports/moonlighter/port.env`. IP do RG43H desconhecido (<IP-do-console> respondeu com
chave de host nova e recusou a chave do PC).

**RG43H Pro é `ark@<IP-do-console>`** (senha padrão; sem chave no PC; acesso via paramiko). 963 MB RAM, painel 1024x768.
Medido em jogo: **26–28 fps** (p99 ~40 ms), **RSS ~520 MB, swap 0**, heap Mono 64 MB → cabe em 1 GB (ao contrário do GK).
Plugins nativos (DigitalSun, Logitech, Sony) só dão DllNotFoundException na 1ª chamada e o jogo segue.
Causa do corte: `data/external/options.ini` ([SCREEN] Width=1920 Height=1080 por padrão). Aplicado no aparelho:
`export UA_ASPECT=16:9` no port.env (backup port.env.orig) e options.ini 1024x576 (backup options.ini.orig).
Com 16:9 o log mostra `render size 1024x576`; ~33 fps no menu/início, RSS 450–465 MB, swap do processo 0, CPU 82 °C a
1,6 GHz, ua_host 100% de um núcleo. Select+Start não fecha (Bruno não conseguiu sair; fechado por SIGTERM via ssh) → mesmo
problema do GK, falta corrigir no lançador. Falta o Bruno confirmar HUD/corte na tela. Se resolver, o port precisa gravar o options.ini na instalação (hook de setup) com o tamanho 16:9
do painel.

## Correções no port (19/11 tarde) — zip regerado, `moonlighter.zip` aqui

- **Select+Start**: o ini gerado tem `[controls]` vazio, que DESLIGA a camada de atalho do gptokeyb2 (docs/input.md
  do pmunity). Além disso, no RG43H/RG52 o Select (b8) é `back` e `guide` ao mesmo tempo e HOTKEY vem vazio.
  `-H back` sozinho não funcionou. Correção: `moonlighter.ini` próprio (aqui na pasta) com `back/guide = hold_state
  hk_hotkey`, `start = exit` no estado (e o inverso). O `package.sh` copia esse ini por cima do gerado. Aplicado no
  RG43H (backup moonlighter.ini.orig); **falta o Bruno confirmar**. Vale portar para o GK.
- **Texturas por RAM**: gancho `hooks/pre_convert.sh` tira o passo `textures` do convert.json quando MemTotal > 1536 MB
  (RG52 = 1968 MB → texturas originais; 1 GB → ASTC 4x4). sed testado no convert.json real.
- **Resolução**: gancho `hooks/post_install.sh` grava `data/external/options.ini` completo (padrões do jogo, LF) com o
  maior 16:9 do painel (fb0 virtual_size; retrato conta como paisagem), só se não existir. `UA_ASPECT = "16:9"` no
  [runtime]. Ganchos ligados em `[files] hooks` do port.toml; `package.sh` copia de `hooks/`.
- Ganchos não testados no aparelho (o RG43H já estava instalado).
- **Select+Start RESOLVIDO (testado no RG43H)**: nem o ini próprio fez o gptokeyb2 pegar o combo. Solução:
  `exitwatch.py` (aqui na pasta; vai no port por `files.extra`): acha os eventN com BTN_SELECT+BTN_START pelas
  capabilities, espera o ua_host daquela pasta, SIGTERM (SIGKILL 4 s depois). O `package.sh` põe 2 linhas no
  `Moonlighter.sh` logo após o `$GPTOKEYB2` (só roda se houver python3). Bruno confirmou "fechou". Serve para o GK.
- RG43H: lançador novo instalado (backup `moonlighter/Moonlighter.sh.orig`).
- **RG52 Mini**: cartão com o zip novo + exitwatch + instalador GOG em gamedata (hash ok). Setup ainda não rodou:
  deve pular o ASTC (1968 MB > 1536) e gravar options.ini 16:9 do painel. Medir memória e fps.
- **RG52 medido (`ark@<IP-do-console>`, senha padrão, paramiko)**: setup 13 min (14:23→14:36), 1614 MB no cartão;
  ganchos ok ("original textures (no ASTC step)", "options.ini at 1280x720 (panel 1280x720)"); exitwatch rodando.
  Em jogo: **22–26 fps** (estável 25, p99 43 ms) em 1280x720 nativo, **RSS ~980 MB, swap 0**, 680 MB disponíveis,
  ua_host 73% de um núcleo (CPU total 19%) → provável limite de GPU/banda (1,56x os pixels do RG43H + texturas
  sem compressão). Teste possível: `UA_RENDER_SIZE=960x540` ou 1024x576 no port.env (não feito).
- **RG52 com `UA_RENDER_SIZE=960x540`** (port.env + options.ini 960x540; backups .orig; log anterior em
  /tmp/ml-log-1280.txt no RG52): **32–36 fps** (picos 44, quedas 27), p99 40–68 ms, RSS 890–1020 MB, sem swap.
  Ganho de ~10 fps → confirma limite de GPU. Falta a opinião do Bruno sobre a nitidez. Se ficar, levar para o port:
  render size + options.ini do gancho no mesmo tamanho (cuidar para não afetar o RG43H).
- Bruno aprovou a nitidez → **feito no port**: `post_install.sh` põe `UA_RENDER_SIZE=960x540` no port.env e
  options.ini 960x540 quando o 16:9 do painel passa de 1024 de largura; senão o painel (RG43H 1024x576, R36S 640x360).
  Testado com painéis falsos no WSL; zip regerado.
- Pacote pessoal p/ o R36S (port + instalador GOG em gamedata, 590 MB, só uso do Bruno, NÃO distribuir):
  `C:\Users\<usuario>\OneDrive\Área de Trabalho\moonlighter-com-jogo-R36S.zip`. No R36S o setup converte ASTC na CPU A35.

## Próximo

1. Bruno abre "Moonlighter" no RG43H: setup (converte texturas, demora) e depois o jogo. Trazer `ports/moonlighter/log.txt`.
2. Riscos conhecidos: memória (texturas 5,3 GB → ~1,3 GB ASTC, carregadas por cena); P/Invoke em
   DigitalSunGamesNativePlugin/libCSteamworks sem stub (não conferido se a build GOG chama); Select+Start (no GK o
   gptokeyb2 não pegou o combo); resolução.
3. Faltam para publicar: screenshot, desc, thanks, pmu com licenças oficiais (build_pmu.sh).
