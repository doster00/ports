# Handoff: port de The Swords of Ditto para o PortMaster

Estado em 2026-10-28. Cole este arquivo (ou peça para a nova sessão lê-lo) no início da conversa. Idioma do usuário: português (pt-BR).

## Objetivo
Criar um port **oficial** de The Swords of Ditto (GameMaker, YYC, Android) para o PortMaster, via gmloader-next. Requisitos do usuário:
- O pacote **não** leva APK, OBB nem `game.droid`, nem o `libyoyo.so` da Devolver, nada que gere problema de pirataria. O jogador fornece APK e OBB do próprio aparelho Android.
- Cuidado extra com `port.json`, controles e README (submissão ao repositório PortsMaster/PortMaster-New).
- **Não trazer nada do "nextos"** (a pasta `oooold` no cartão é de outro projeto; o usuário pediu para ignorar). Usar só ferramentas e padrões do PortMaster.

## Conclusões técnicas verificadas
- O jogo é **YYC**: o `game.droid` não tem os chunks CODE/VARI/FUNC, e o `libyoyo.so` arm64 tem 42 MB (runner VM comum ~6 MB). YYC só é portável **a partir do build Android**, porque o gmloader roda o runner Android. A versão de PC não serve.
- O APK (`com.devolver.Swordsofditto`, v1.1.1, versionCode 1001002, arm64-v8a) tem só o runtime. Os dados ficam no OBB `main.1001002.com.devolver.Swordsofditto.obb` (734 MB, zip com `assets/game.droid` de 912 MB, texturas 476 MB, áudio 219 MB, sprites 211 MB).
- Extração do celular: `adb` em `C:\Users\<usuario>\Downloads\platform-tools\adb.exe`; `pm path` → `adb pull`; OBB em `/sdcard/Android/obb/com.devolver.Swordsofditto/`. Em PowerShell não usar `2>&1` com adb.
- Hash do APK extraído: SHA256 `A155D6701114D929E0745CDC583905DA1145463842814E7B18DEBEEEB7109324` (65.252.365 bytes). Hash do OBB: `F721B5E6FB328EC0EC5600A7803FD2814A1F558040F23D3D52B9622BAC5FACB1`.
- Não existe port deste jogo no PortMaster-New (404 em `ports/swordsofditto`). Steam: app 619780 ("Mormo's Curse"). Google Play: `com.devolver.Swordsofditto`. Lançamento 2018-04-24, Onebitbeyond / Devolver Digital.

## Design do port (como foi montado)
```
ports/swordsofditto/
  Swords of Ditto.sh   port.json   README.md   gameinfo.xml   screenshot.png (falta)
  swordsofditto/
    gmloadernext.aarch64  gmloader.json  swordsofditto.gptk
    lib/arm64-v8a/{libc++_shared.so,libcompiler_rt.so,libm.so}   licenses/{gmloader-next.LICENSE,bionic.LICENSE}
    assets/ (jogador coloca APK + OBB)   saves/
```
- Script: padrão do PortMaster (controlfolder, `control.txt`, `get_controls`, log, `$GPTOKEYB`, `pm_platform_helper`, `pm_finish`). Na primeira execução a função `build_game_port` acha `*.apk` e `*.obb` em `assets/`, checa `unzip`/`zip` e 3,5 GB livres, extrai `assets/*` do OBB e `lib/arm64-v8a/libyoyo.so` do APK para `tmp/`, gera `game.port` (`zip -0`), e só então remove tmp, APK e OBB. Funciona: gerou 1,2 GB no aparelho.
- `gmloader.json`: `save_dir saves`, `apk_path game.port`, `force_platform os_android`, demais chaves padrão (disable_* false, rumble_scale 1.0, show_cursor false).
- `.gptk`: todos os botões desmapeados (`"`), o jogo lê o controle direto; gptokeyb serve só para Start+Select. **Não testado.**
- `port.json`: version 4, name `swordsofditto.zip`, items `["Swords of Ditto.sh","swordsofditto"]`, title "The Swords of Ditto", porter `TODO_PORTER_NAME`, genres `["rpg","action"]` (a validar no gerador), rtr false, availability `paid`, store [Google Play, Steam 619780], arch `["aarch64"]`, `inst` explicando que APK+OBB do Android vão em `ports/swordsofditto/assets` e que a primeira execução leva tempo e ~3,5 GB.
- `gameinfo.xml`: path `./Swords of Ditto.sh`, releasedate `20180424T000000`, developer Onebitbeyond, publisher Devolver Digital, genre Action RPG, image `./swordsofditto/screenshot.png`.
- README: agradece Onebitbeyond/Devolver e JohnnyonFlame (GMLoader-next); instruções de instalação; controles **ainda TODO** (só Start+Select).
- `.gitignore` recomendado: `/work/`, `/ports/*/*/assets/*`, `*.port`, `*.apk`, `*.obb`, `saves/`, `log.txt`.

## Loader: qual usar
Builds diferentes de `gmloadernext.aarch64` nos ports oficiais se comportam diferente:
- **Downwell (962 KB) e Nuclear Throne (1,03 MB): funcionam** com este runner (passam da ligação das bibliotecas e iniciam o runner YoYo). Usar o do Downwell. Fonte: `raw.githubusercontent.com/PortsMaster/PortMaster-New/main/ports/downwell/downwell/gmloadernext.aarch64`.
- Deltarune (1,12 MB): falha com `Failed to load module 'libstdc++.so'` (o runner deste jogo lista `libstdc++.so` em NEEDED); com um stub vazio dá segfault ao ligar `libc++_shared.so`. **Não usar.**
- Undertale (843 KB): exige `libzip.so.4`. Não usar.
- Mensagens inofensivas: `libopenal.so` ausente, `Symbol "ExecuteIt" not found`, `RunnerJNILib does not have method ...`.

## Bloqueio atual: memória
Aparelho de teste: **rg43h**, RK3562, **960 MB de RAM**, dArkOS (Debian), kernel 5.10, SD em `/roms` (exFAT), zram0 de 1,5 GB (lzo-rle) + partição swap de 256 MB, Mali. O runner lê o `game.droid` inteiro (912 MB) para a RAM → **OOM-kill** (`Out of memory: Killed process`, exit 137).
Testes feitos com amostragem de memória e `oom_score_adj=1000` só no jogo:
- swap atual: morreu em ~12 s;
- vm tunado (swappiness 200, watermark_scale_factor 300, min_free_kbytes 40000): ~20 s; o zram chegou a 1,1 GB originais ocupando 748 MB de RAM (compressão 1,5:1, dado já comprimido) e `MemAvailable` foi a 0. Valores restaurados (100/10/3931).
Conclusão: swap/zram **não resolve** sozinho; memória de textura da GPU também não vai para swap.

## Próximo passo (aguarda aval do usuário)
Encolher o `game.droid` pelo caminho oficial do PortMaster (como o Deltarune/Downwell): `tools/patchscript` + `$controlfolder/utils/patcher.txt` (envs PATCHER_FILE, PATCHER_GAME, PATCHER_TIME, ESUDO), com `gmtoolkit` (texturas em ASTC, threads por RAM, `gmtoolkit --check` retorna 0/2), UndertaleModCli, `gmKtool.py` (áudio) e ffmpeg conforme preciso. O aparelho já tem `/opt/system/Tools/PortMaster/libs/gmtoolkit.squashfs` (120 MB) e `dotnet-8.0.12.squashfs`; também 7zzs, innoextract, astcenc, xdelta3. Não há garantia de que caiba em 1 GB mesmo assim; alternativa: validar o resto do port num aparelho com ≥2 GB.
Modelos para estudar: `ports/downwell/downwell/tools/patchscript` (5,5 KB) e `ports/deltarune/deltarune/tools/patchscript` (10,8 KB) em PortMaster-New, e `libs/` do controlfolder.

## Pendências para submissão
1. Nome do porter no `port.json`. 2. Controles reais no README e no `.gptk` (testar com o jogo rodando). 3. `screenshot.png` 4:3 ≥640×480 de gameplay. 4. Validar genres no gerador oficial. 5. Permissão da Devolver/Onebitbeyond (o PortMaster costuma pedir para jogos pagos). 6. Testes obrigatórios em AmberELEC, dArkOS, muOS, ROCKNIX, Knulli + thread no #testing-n-dev do Discord. 7. Confirmar o mecanismo do caminho de imagem no `gameinfo.xml`.

## Ambiente e acesso
- Windows 11, projeto em `D:\Projetos\PortMaster-New`. Tudo que existia ali (`.git`, `.claude/skills/portmaster-port`, `ports/`, `work/`) **sumiu** durante a sessão; eu não apaguei. O usuário não confirmou se foi de propósito. Recuperar: o script, `gmloader.json`, `.gptk`, loader e libs estão no aparelho em `/roms/ports/swordsofditto/` e `/roms/ports/Swords of Ditto.sh`; o resto está descrito acima.
- Aparelho: SSH `ark@<IP-do-console>` (senha padrão do dArkOS, passada pelo usuário no chat; a chave do host mudou porque o sistema foi reinstalado, impressão digital `SHA256:EREltM7r7Zy5Tqrqzdi6WY8AycWAzn1b6UnMOSQzX5Y`). Usar `plink -batch -hostkey <fingerprint> -pw ... ark@<IP-do-console> ...` e `pscp` (PuTTY em `C:\Program Files\PuTTY`). No aparelho: `sudo` sem senha; `sysctl`/`swapon` fora do PATH (usar `/usr/sbin` ou `sudo tee /proc/sys/...`); `gcc` instalado; `dmesg` para OOM. Evitar `pkill -f gmloadernext` num comando SSH (mata a própria sessão).
- O sistema bloqueou executar o UTMT CLI baixado (`UTMT_CLI_v0.9.2.0-Windows.zip`, release 0.9.2.0 de UnderminersTeam/UndertaleModTool). Pedir permissão ao usuário antes de tentar de novo; ou rodar no aparelho com o dotnet do PortMaster.
- Sem Python no PATH do Windows; usar PowerShell/.NET para ler zips (`System.IO.Compression`).
- Fontes úteis: portmaster.games/porting.html e packaging.html; github.com/PortsMaster/gmloader-next; API `api.github.com/repos/PortsMaster/PortMaster-New/contents/ports/<nome>` e `raw.githubusercontent.com/.../main/ports/<nome>/<arquivo>`. As páginas runtimes/supported-devices/developer-details do site são renderizadas por JS e vêm vazias.
