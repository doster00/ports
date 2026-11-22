# Hades

| | |
|---|---|
| Estado | **funciona** |
| Aparelhos | RG52 Mini, RG43H, R36S |
| Como funciona | so_loader `hdloader` sobre o gmloader-next (carrega o `libhades.so` + o Mach-O iOS) |
| O jogador fornece | APK do jogador |
| Terceiros (não inclusos) | gmloader-next (GPLv2; `tools/get-deps.sh` baixa), astcenc (Apache-2.0) |
| Licença do que está aqui | GPL-2.0 (derivado do gmloader-next) |

Roda no RG52 e no RG43H; no R36S ~23,5 fps (wsi=fake + texhalf + filemap). Falta o `Hades.sh` do R36S e testar combate. `hades-texreduce/` reduz texturas; `hades-menu-fix/` é um mod da ordem do menu.

Nenhum arquivo do jogo está nesta pasta.
