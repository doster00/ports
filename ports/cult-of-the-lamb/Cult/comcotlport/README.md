## Notes

com.cotl.port para consoles portateis Linux ARM (RK3326 / RK3562 / RK3566), a partir da build Android.
Este port NAO contem arquivos do jogo: voce precisa da sua propria copia.

Rota: `unity` (portmaster-unity)

## Instalacao

1. Copie o conteudo do zip para a pasta `ports/` do cartao.
2. Copie o seu APK (ou XAPK; ou `base.apk` + splits + `.obb`) para `ports/comcotlport/gamedata/`.
3. Abra o jogo pelo menu Ports. A primeira abertura instala (log em `ports/comcotlport/patchlog.txt`).

## Ajustes (resolucao e qualidade)

Edite `ports/comcotlport/conf/apkport.ini`:

| ajuste | efeito nesta rota |
|---|---|
| `render.width/height` | UA_RENDER_SIZE=<w>x<h> |
| `render.scale` | UA_RENDER_SCALE |
| `render.aspect` | UA_ASPECT=<w>:<h> |
| `render.fps` | UA_FRAME_RATE (android | desktop | numero) |
| `quality.level` | UA_QUALITY (tetos de MSAA/luzes/sombras em tempo de execucao) |
| `quality.texture_scale` | sem efeito nesta rota (as texturas sao as do APK) |

- `display.mali = firmware`: se o port embutir um `libMali.so` em `libs/`, ele e trocado pelo Mali do firmware.
- `display.rotate = auto`: em painel fisico vertical usa glibc/SDL2/ALSA do sistema para a imagem sair em paisagem.

Diagnostico: `ports/comcotlport/log.txt` (a primeira linha `[apkport]` mostra SoC, painel, render e Mali usados).

## Thanks

Gerado com apkport. Runtime: https://github.com/ruslan-k/portmaster-unity.
