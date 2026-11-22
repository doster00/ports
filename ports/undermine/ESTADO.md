# UnderMine (Linux, repack Steam 1.2.1.16) — avaliação em 19/11/2026

Só avaliado; nada construído. Repack (YSI do Kron4ek, com Goldberg em `Plugins/steam_settings`): uso só para estudo e uso pessoal, nunca distribuir dados do jogo.

## Extração
`C:\Users\<usuario>\Downloads\undermine_v1.2.1.16.run` = script YSI + tar.zst nos últimos `arcsz=145022345` bytes:
`tail -c 145022345 undermine_v1.2.1.16.run | tar -I zstd -xf -` (no WSL) → `game\UnderMine\` (637 MB).

## port check (`check.sh`, saída em `port-check.txt`, exit 0)
- Unity **2019.4.17f1, Mono** .NET 4.x, shaders glcore, 76 cenas, 1920x1080, gamma.
- Rota recomendada **android** (doador `donor-2019.4.17f1-mono-armv7.apk`; receita do GK/Moonlighter). Também mono-arm64, il2cpp-arm64 e box64.
- Rewired (DLL) → asmpatch rewired-android; UI navega com o pad (UA_POINTER=1 se precisar).
- dataPath com System.IO (RoomManager.get_RoomScenes, LoadGameCoroutine) → `android_data.data_path = true`.
- Texturas: 197 MB de DXT → ~815 MB em RGBA no aparelho → passo `textures` (ASTC) obrigatório em 1 GB.
- Vídeo: 1 VideoPlayer VP8 (decodificação embutida).
- Plugins: libsteam_api → stub; Discord/sdkencryptedappticket → stub ou não chamados (conferir).

## Bloqueio principal: FMOD
- Todo o som é FMOD Studio (6 bancos em StreamingAssets, 99 MB). `FMOD.VERSION.number = 131335` = **FMOD 2.01.07**.
- Bancos formato **0x87** (FMOD 2.x): o player FMOD próprio do pmunity só lê 0x67 (FMOD 1.10) → não serve.
- Precisa de libfmodstudio.so (+ libfmod.so) **ARM da linha 2.01** (FMOD Engine para Linux traz arm/arm64; download exige conta grátis em fmod.com, feito pelo Bruno). Ligar por `plugins.map` (`map fmodstudio lib libfmodstudio.so`, docs/plugins.md).
- Licença do FMOD: as libs ARM não podem ir num port público sem checar a EULA; para uso pessoal ok.
- Sem FMOD ARM o jogo roda mudo (ou para, segundo o port check).
- libresonanceaudio: nenhum banco cita "resonance" → provavelmente não usado.

## Próximo (se o Bruno quiser seguir)
1. Bruno baixa o FMOD Engine Linux 2.01.x (o mais próximo de 2.01.07) em fmod.com.
2. Doador 2019.4.17f1 Mono armv7 (instalar editor 2019.4.17f1 + Android Build Support pelo Hub).
3. `port new` em `~/gk/ports/undermine` com textures + data_path + asmpatch auto + lib FMOD armhf.

## 19/11/2026 noite — port feito e rodando no RG52
- FMOD: Bruno baixou FMOD Engine 2.01.07 Linux + Android (`fmod\`). Rota usada: libs **Android armeabi-v7a** (recomendação do pmunity, docs/plugins.md). Gancho `hooks/post_install.sh` tira libfmod/libfmodstudio/libresonanceaudio do `fmodstudioapi20107android.tar.gz` posto em gamedata/ → `fmod-lib/` + `lib/`. FMOD não vai no zip.
- Doador `donors\donor-2019.4.17f1-mono-armv7.apk` (sha 562643e8…), projeto copiado do Moonlighter (NET_Standard_2_0), editor 2019.4.17f1 instalado pelo Bruno.
- Port: WSL `~/gk/ports/undermine`, `package.sh` aqui (ajusta port.toml, regenera, empacota, copia `undermine.zip`).
- **Trava no loading = Steam**: `Thor.Game.LoadCoroutine` chama `SteamUtils.GetServerRealTime()` sem checar `SteamManager.Initialized` → exceção mata a corrotina. `umpatch.py` (padrão de bytes, 24 bytes → NOP; também tira o aviso "Unable to initialize Steam!" do TitleEncounter.OnGUI) aplicado no APK instalado do RG52 (backup `UnderMine.apk.orig`) e no port via `hooks/pre_convert.sh` (não testado em instalação nova).
- RG52 agora em **<IP-do-console>** (rede 1.x). SFTP não funciona; Git Bash converte caminhos `/...` (usar `MSYS_NO_PATHCONV=1`). `pkill -f` casa com o próprio comando ssh: usar `[u]a_host`.
- Setup no RG52: 2 min. Loading do jogo ~70 s (cena Pool: engasgos de 1–4 s). Em jogo: **30–35 fps**, quedas a 12–17 em trocas de sala; **RSS ~1,1 GB**, heap Mono 224 MB, 72 °C, 2016 MHz. FMOD carregou os 6 bancos. Para o RG43H (1 GB) vai precisar de corte de memória.
- Cartão do RG52 caiu 2x no leitor antigo do PC durante cópia grande; com adaptador novo ok.
- **Sombra parada na tela** (relato do Bruno, 1ª sessão; na 2ª abertura não apareceu mais). Captura `shot.req` sem a sombra visível não mostrou nada. Suspeitas no código: (1) `Thor.LightView`: grade de luz presa à câmera, cores calculadas em thread própria (mThreadRunning) → atraso deixa escuridão da sala anterior; (2) `DebrisCamera` (clearFlags Depth, alvo próprio) limpa só por `CameraController.ClearDebris` → marcas de explosão/destroços. Próximo se voltar: `touch shot.req` com a sombra na tela e ver se some parado (luz) ou fica até sair da sala (destroços).
- Sessão longa: 608 s a ~30 fps, RSS subiu até 1,19 GB, heap Mono 256 MB; console foi religado com o jogo aberto (log sem "game exited").
