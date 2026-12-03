# Estado do projeto

- Atualizado em: 01/12/2026 (manhã; doster00 longe do console, testes por SSH)
- Objetivo e critério de conclusão: Rush Rally Origins jogável no **R36S** (foco desde 01/12; antes RG43H) — imagem,
  controle, som, saves — a partir do APK do usuário.
- Projeto: `src/` (loader próprio), binário `build/rushrally`; ciclo `bash scripts/cycle.sh <seg> <capturas> <rótulo>`
  (Git Bash; padrão R36S `HOST=ark@$CONSOLE_IP CAP=req`; RG43H: `HOST=ark@$CONSOLE_IP CAP=kms`;
  `AUTOKEYS="t:keycode[:dur],..."`, `GDB=1`, `NOBUILD=1`, `EXTRAENV`). Históricos: `experiments/2026-11-30-primeira-execucao.md`
  (RG43H) e `experiments/2026-12-01-r36s.md` (R36S).
- R36S: dArkOS Debian 13, glibc 2.41, `ark@$CONSOLE_IP` (hostname dArkOSen-r36), 640x480, 895 MB + zram 511 MB.
  O mesmo binário serve ao RG43H.
- `.so` do jogo SHA256 `9f13e497151ac7e1c5413dbd56623ce9da83d1475400ad52d8284edcf1f25a32`. Binário testado por último:
  `054271fd…e6ea`.
- No cartão do R36S: `/roms/ports/rushrally/{rushrally,gamedata/,save/}` + `/roms/ports/Rush Rally Origins.sh`.

## Último resultado confirmado (por captura própria glReadPixels, não pelo usuário)
- Título, menus, perfil, escolha de carro e **corrida (pilotagem) renderizam** em 640x480 nativo.
- FPS (`[fps]` no swap): corrida 26–28, menus ~25; abertura ~70 s a 5–9 fps em toda execução ("Setting up device…").
- RSS: 600–750 MB na abertura, ~610 MB nos menus, 450–590 MB na corrida; zram até ~260 MB. Sem OOM.
- Saves: `save/globaldata.dat`, `save/savedata.rr` (perfil) gravados.
- Controle: **R2 acelera** (confirmado pelo doster00, 01/12); menus navegam.
- Som: **funciona** (doster00, 01/12) depois de tirar a atenuação herdada do NextOS e forçar ALSA. Estava picotado; agora há
  thread de áudio própria (faltas medidas 10–16/5 s → 0) — falta o doster00 ouvir.
- Abertura: cache de shaders do driver em `save/shadercache/` (via `egl_register_gles_blob_cache_callbacks` do libmali):
  título aos ~35 s (antes ~70 s) a partir da 2ª abertura. Binário atual `8f0ca1b4…7e`.
- Trava "ao entrar na corrida" (RG43H t9 e R36S t15) **resolvida**: `EGL_MIN/MAX_SWAP_INTERVAL` 0/0 → fps 0 → `SetFixedFDT(inf)`
  → limitador de quadro em laço infinito. Agora 1/2.

## Som (01/12 noite)
- Reamostrador corrigido (perdia quadros a cada bloco de 23 ms → chiado), ganho padrão 0,5 (antes saturava com 2 streams
  em escala cheia), reserva da fila 60 ms. Binário `d32f5e4d…` no cartão. Ajustes: `RR_GAIN`, `RR_AUDIORES`, `RR_AUDIOSAMPLES`,
  `RR_WAVDUMP` (grava a saída). Detalhes em `experiments/2026-12-01-r36s.md`.

## Próximo teste
0. doster00: som na corrida com o binário `d32f5e4d…` (volume baixo demais? → subir `RR_GAIN` para 0,7).
1. doster00: som sem picotar? abertura mais curta (a partir da 2ª vez)?
2. Restam ~15 s a 7–10 fps na abertura (GraphicsDetect + carga?) — medir antes de mexer.
3. doster00: imagem, som, controle (A/B, R2, direcional/analógico), Select+Start, saves ao reabrir.
4. README e pacote sem dados.

## Validação
local ✔ / aparelho R36S ✔ roda / imagem ✔ por captura (menus e corrida) / controle ✔ R2 acelera (doster00) / áudio ✔ tem som (doster00), picotado corrigido por medição /
saves ◐ gravam / confirmação do usuário —

## Limitações
Sem rede, loja, login Google, conquistas, anúncios, vibração, teclado virtual (nomes ficam no padrão).
APK é repack "mod" APKVISION: só estudo, nunca distribuir dados nem a .so.
