# FIFA 26 Delta (base FIFA 14 Android)

| | |
|---|---|
| Estado | **funciona, falta teste final** |
| Aparelhos | RG52 Mini (RG43 previsto) |
| Como funciona | so_loader: adaptador `libfifa14.so` derivado do port do Dani |
| O jogador fornece | APK + OBB + dados do jogador |
| Terceiros (não inclusos) | base so-loader/NextOS, port do Dani |
| Licença do que está aqui | GPL-3.0 (derivado do port do Dani) |

16:9 nativo e controles (esquema "Clássico") ok no RG52. Falta o teste do Bruno, RG43, README e versão para distribuir. Ultimate Team fecha o jogo. **Para compilar:** os cabeçalhos de `include/` (jni.h da AOSP, so_util/encodings da base so-loader) não estão aqui; repor a partir da base NextOS. `FIFA14-RG52/` é a correção antiga do libzip.

Nenhum arquivo do jogo está nesta pasta.
