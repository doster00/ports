# Skul: The Hero Slayer

| | |
|---|---|
| Estado | **funciona (rota Linux)** |
| Aparelhos | RG52 Mini, R36S |
| Como funciona | rota que funciona: pmunity com a build Linux (Unity 2020.3.34f1 Mono, `skul-linux/`). Rota antiga: APK (`Port-Skul/`) |
| O jogador fornece | build Linux do jogo + player Unity |
| Terceiros (não inclusos) | portmaster-unity |
| Licença do que está aqui | nossos scripts; adaptador GPL-3.0-or-later |

Rota Linux: RG52 ~48 fps com texturas ASTC; R36S 27–31 fps em 640x360. Tela de título preta corrigida no RG52 com `skul-linux/skul-title-hdr.cs` (HDR na câmera do título; falta aplicar no R36S). Ver `skul-linux/ESTADO.md`. A rota APK parou: o `libunity.so` da Play tem PairIP (não contornar).

Nenhum arquivo do jogo está nesta pasta.
