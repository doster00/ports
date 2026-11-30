# Monster Sanctuary

| | |
|---|---|
| Estado | **funciona** (40–58 fps) |
| Aparelhos | R36S |
| Como funciona | pmunity (build Linux, Unity 2018.4.30f1 Mono) |
| O jogador fornece | jogo do jogador (build Linux) + doador Unity |
| Terceiros (não inclusos) | portmaster-unity, player Android da Unity (doador) |
| Port | doster00 |
| Licença do que está aqui | nossos scripts |

As faixas do 4:3 foram mantidas: o patch de corte (`aspect/apkswap.py`, troca do `Assembly-CSharp.dll` no APK
do aparelho) cortava a imagem e foi revertido. `package.sh`, `portnew.sh`, `rebuild*.sh`, `fix-and-pack.sh`
geram e empacotam o port (zip sem dados do jogo).

Nenhum arquivo do jogo está nesta pasta.
