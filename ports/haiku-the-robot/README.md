# Haiku, the Robot

| | |
|---|---|
| Estado | **funciona** |
| Aparelhos | R36S |
| Como funciona | pmunity (Unity 2019.4.36f1 Mono) + FMOD 2.00.09 Android + `grabfix` |
| O jogador fornece | jogo do jogador + FMOD Engine 2.00.09 Android (fmod.com) + doador Unity |
| Terceiros (não inclusos) | portmaster-unity, FMOD, player Android da Unity (doador) |
| Port | doster00 |
| Licença do que está aqui | nossos scripts |

- `grabfix/`: corrige a metade espelhada/transparente dos shaders que leem a cópia da tela (inversão D3D
  `UNITY_UV_STARTS_AT_TOP` no GLES convertido); `grabfix-apply.py` aplica, `grabscan.py` procura os shaders afetados.
- `hooks/`: `post_install` instala as bibliotecas FMOD Android da versão do jogo; `post_convert` aplica o grabfix.
- `package.sh` / `pack-only.sh`: geram e empacotam o port (zip sem dados do jogo).

Nenhum arquivo do jogo está nesta pasta.
