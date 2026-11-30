# Skelethrone: The Chronicles of Ericona

Nada testado no aparelho. Não distribuir nada do jogo.

## Versão completa (GOG 1.5.5.0, build 82194): análise de 23/11/2026

Instalada pelo GOG Galaxy em `C:\Program Files\GOG Galaxy\Games\skelethronetcoe` (instalador offline em
Downloads não abre com innoextract 1.9). DLC "The Jewel in the Skull" tem instalador à parte, não analisado.

- **GameMaker VM**: CODE 6,1 MB, VARI, FUNC presentes; options.ini sem [LLVM-WINDOWS]. gmloader-next serve.
- Bytecode 17; mesmos chunks da demo; sem PSEM/PSYS; exe tem rollback (GMSessionListener) → runtime
  ~2022.11–2023.1 (estimativa). O exe tem exatamente o mesmo tamanho do da demo (7.080.448) → mesmo runtime.
- data.win 283 MB (ROOM 242 MB, SPRT 25 MB, CODE 6 MB); TXTR só com 4 páginas internas.
- **Texturas externas (grupos dinâmicos)**: `texgroups/` 1,5 GB, 867 arquivos `.yytex` em QOI puro (`fioq`),
  724 deles 2048x2048; 257 grupos (maior: Titan, 26 páginas ≈ 436 MB descomprimido). Carregamento por
  grupo, sob demanda, feito pelo próprio runner.
- Vídeos: intro.mp4 (51 MB) e scene_01.mp4, via video_open → gmloader-next tem reimplementação com ffmpeg.
- Som: 974 sons, 1 audiogroup, 972 .ogg soltos (streaming).
- Extensões: GOG.dll (Galaxy), NekoPresence_x64.dll (Discord) → `disable_extensions: true`; conferir se o
  jogo trava esperando gog_*/np_* ao iniciar.

## Port montado (23/11/2026, não testado)

`port/`: `Skelethrone.sh` + `skelethrone/` com runtime do port Deltarune do PortMaster-New (baixado em
`ref-deltarune/`): gmloadernext.aarch64 (1,12 MB), `assets/base.port` (libyoyo.so 9,4 MB + libc++_shared),
`libs/libgmlvideo-ffmpeg.so`, `lib/arm64-v8a/` (libc++_shared, libcompiler_rt, libm), licenças.
A libyoyo.so tem o mesmo esquema de texturas externas do exe Windows (`%s/%s_%d%s`, `texture_%d.yytex`).
`gmloader.json`: os_windows, disable_extensions true, plugin de vídeo. `.gptk` todo desmapeado.
Na 1ª execução o launcher move os arquivos do jogo de `assets/` (ou `assets/<pasta>/`) para um stage,
renomeia data.win → game.droid e grava `assets/skelethrone.port` = base.port + assets/ (7zzs, -mx=0).

## Riscos

1. Versão do libyoyo.so Android: precisa ser compatível com bytecode 17 e grupos de textura dinâmicos.
2. Memória de textura por área (RG52 2 GB ok? 1 GB quase certo que não sem reduzir).
   Reduzir .yytex 2048→1024 é fácil de fazer; falta confirmar se o runner aceita página menor que a declarada
   (UVs do TPAG em pixels).
3. Vídeo MP4 em H.264 no ffmpeg por software no RK3326.

## Demo 2024 (descartada)

Em `demo/`: mesmo motor, mas texturas dentro do data.win (716 MB). doster00 preferiu avaliar a completa antes.
