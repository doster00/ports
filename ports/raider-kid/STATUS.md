# Estado do projeto

- Atualizado em: 29/11/2026
- Objetivo e critério de conclusão: Raider Kid and the Ruby Chest jogável (imagem, som, controle, save) no RG43H, com zip sem dados do jogo.
- Projeto / branch / commit: pasta nova; port pmunity ainda não gerado.
- Aparelho físico, revisão e firmware: alvo RG43H Pro 2 GB (dArkOS 1.13 nosso); depois R36S/RG43V (o jogo é leve).
- Backend: pmunity rota `android` (player Unity Mono armv7 + doador 6000.0.67f1), shaders D3D11 → GLES3 por pmhlslcc no aparelho.
- Jogo: Steam appid 1085040, buildid 22996220, `C:/Program Files (x86)/Steam/steamapps/common/Raider Kid and the Ruby Chest`
  (Windows x86-64, `Ruby.exe`). Cópia de trabalho no WSL: `~/gk/raiderkid/game` (não distribuir).
- Último resultado confirmado: `pmu port check` (pmunity 0962e17, pmu nativo de 28/11) → `port-check.txt`:
  Unity **6000.0.67f1 Mono** (.NET 4.x, bdwgc), Direct3D11, 8 cenas, tela 480x432, gamma, **Input System** (sem Rewired),
  dados 150 MB (texturas ~40 MB: RGBA32 34 MB), Steamworks.NET, sem FMOD/Wwise/vídeo. Rotas aceitas: android (recomendada),
  il2cpp-arm64, mono-arm64. box64 não (sem build Linux).
- Riscos: (1) a conversão D3D11 está validada upstream só até Unity 2022.3; Unity 6 foi testado com builds Linux.
  (2) Windows 2021.2+ precisa das bibliotecas de classe Unix do doador (`pmu winbcl --donor`) e do `netstandard.dll`.
  (3) Input System precisa do asmpatch `inputsystem-android` (o check já o seleciona com asmpatch auto).
  (4) Steam: o runtime tem stub; conferir se o jogo segue sem `SteamAPI_Init` (UnderMine travou num caso parecido).
  (5) O jogo trava o ponteiro (`Cursor.lockState` em GameManager.Update): provavelmente inofensivo com controle.
- 29/11 (tarde): **doador gerado** `donors/donor-6000.0.67f1-mono-armv7.apk` (sha256 50a5c75e…, receita em
  `donors/receita/LEIA.md`; DonorBuild.cs upstream sem alteração, ~10 min). **Port gerado e empacotado**:
  `scripts/package.sh` (WSL) → `pmu port new` (pmu host `~/gk/target-pmu-host/release/pmu`, `PMUNITY_REPO=~/gk/portmaster-unity`)
  → `~/gk/ports/raiderkid` → `dist/raiderkid.zip` (35,6 MB; doador, ua_host, pmu, asmpatch, pmhlslcc, exitwatch.py;
  conferido sem dados do jogo). port.toml: título, porter, gêneros, paid, asmpatch auto, extra exitwatch.py.
  Launcher com `</dev/null` no ua_host e vigia Select+Start (exitwatch.py).
- 29/11: zip descompactado no cartão do RG43H (EASYROMS, `ports/raiderkid` + `Raider Kid and the Ruby Chest.sh`) e
  jogo da Steam copiado em `ports/raiderkid/gamedata/` (164 arquivos, 200 MB, conferido). Falta rodar o setup no console.
- 29/11 noite: **RODA no RG43H** (setup no console ok). log: SDL KMSDRM 1024x768, 60,0 fps (p99 17,7 ms, pior 24 ms),
  rss 336 MB; SteamAPI_Init falha e o jogo segue. Imagem pequena = moldura de Game Boy ligada (`borderActive` padrão on:
  base 348x196 → escala inteira 2x). Desligando a moldura no menu do jogo: 5x (800x720) — doster00 confirmou que deu certo.
  Possível melhoria: gancho post_install gravando `borderActive`=1 (off) na 1ª instalação. SSH do RG43H: <IP do console>,
  <chave do host>
- Próximo teste: com o RG43H ligado e livre, descompactar `dist/raiderkid.zip` em `ports/` do cartão, pôr o jogo
  (pasta da Steam: `Ruby.exe` + `Ruby_Data`, 198 MB) em `ports/raiderkid/gamedata/`, rodar o setup pelo ES (1ª execução
  converte) e ler `patchlog.txt` + `log.txt`. Atenção: shaders D3D11 em Unity 6 sem teste upstream; SteamAPI_Init sem Steam.
- Validação: local sim / aparelho sim (60 fps) / visual sim (doster00, sem moldura) / áudio não / controle não / saves não.
