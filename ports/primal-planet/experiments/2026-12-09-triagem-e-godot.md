# 09/12/2026 — triagem do Switch e rota Godot no RG43H Pro

## Extração (PC/WSL, só ferramentas e chaves já presentes)
- Entrada: `<pasta-do-jogo>` — base `010083A02515A000` v0 (169.813.509 B) e update `010083A02515A800` v65536 (60.326.898 B).
- `scripts/extract.sh` (WSL Ubuntu-26.04): `tools/switch/nsz2nsp.py` (python3 do WSL, que tem `cryptography`; o Python do Windows só tem no site do usuário, bloqueado por `-I`)
  → `gamedata/nsp/{base,upd}.nsp`; `swpkg.py nsp --hash`: todos os NCAs conferem com o CNMT.
  SHA-256 base.nsp `5fc3a9b1…63f8`, upd.nsp `c7aab0dc…69a5`.
- `nx_extract` (DroidPlay, LibHac) com `~/sw/keys/prod.keys` (o do Switch do usuário, já usado no Animal Well). Lendo os NSZ direto ele lista o conteúdo,
  mas a extração falha ("no Program NCA": NCZ não vira NCA) — por isso a conversão para NSP antes.
- Saída `gamedata/v65536/`: display version 1.0.1; ExeFS (main, sdk, subsdk0/1, rtld, npdm; 80 MB) e RomFS = **um único `project.pck`** (377.833.424 B,
  SHA-256 `c2922aa4c06de9a126a3ef29b961b3dd897a8423e45fa66ae983c72ffcf0cf04`).

## Engine
- `project.pck`: GDPC formato 2, **Godot 4.4.1**, sem criptografia (flags 0, nenhum arquivo cifrado), 7.294 arquivos; GDScript compilado (`.gdc`, tokens zstd),
  sem C#/.NET, sem `.gdextension`. `project.binary`: 2D pixel art 320x180, `stretch/mode=canvas_items`, `scale_mode=integer`, renderer `mobile`,
  `max_fps=60`, física 30 Hz, `threading/worker_pool/max_threads=1`. Autoload `Steam.gd` (não bloqueou nada).
- Rota escolhida: **ignorar o ExeFS** e rodar o pck no runtime Godot 4.4.1 Linux ARM64 do PortMaster (já no cartão: `/roms/tools/PortMaster/libs/godot_4.4.1.squashfs`
  → `godot441.aarch64`, oficial 49a5bc7b6). Nada de DroidPlay/NVN.

## Testes no RG43H Pro (<ip-do-console>, dArkOS, 2 GB) — script `scripts/console/pp-test.sh`
Westonpack `weston_pkg_0.2`: `westonwrap.sh headless noop kiosk crusty_x11egl` + `godot441.aarch64 --main-pack … --display-driver x11 --rendering-driver opengl3_es
--audio-driver ALSA --resolution 1024x768 -f`. ES parado, volume 0, `/tmp/pp-test.run` removido no fim, ES religado.

| Teste | O quê | Resultado | Evidência |
|---|---|---|---|
| t1 | só abrir | título na tela aos 20 s (GLES 3.2 via crusty, libmali g29p1) | `t1/shot-20.png` |
| t2 | A (305) no título | pré-carga (ResourcesPreloader, 62 personagens) a 1–2 FPS por ~45 s, depois menu e introdução a 60 FPS; RSS sobe a 1,43 GB | `t2/mosaic.png`, `t2/mem-*.txt` |
| t3 | New game | menu principal, "Loading…", introdução a 60 FPS | `t3/mosaic.png`, `t3/run.log` |
| t4/t5 | B segurado 2,5 s pula a introdução | "Loading Stillbloom Grove" **para sempre** (60 FPS na tela de carga). Log: `No loader found for resource: (expected type: CompressedTexture2D)` em `cutscene04_*` → `cutscene_dinowakecaveman.scn` → `level_forest01.scn` | `t5/run.log` |
| t6 | `pckfix.py` aplicado | **fase Stillbloom Grove jogável por injeção** (direcional anda, HUD, "Find your family"); 17–26 FPS na fase (maioria ~18), RSS ~1,44 GB | `t6/mosaic.png`, `t6/shot-*.png` |

### Causa do loading infinito
- 165 dos 2.849 `.import` de textura foram exportados só com `path.s3tc=` (`imported_formats: ["s3tc_bptc"]`, cutscenes). O Godot só usa `path.<feature>` se
  `OS.has_feature(feature)`; no GLES3 do Mali `s3tc` é falso → nenhum caminho → recurso não carrega e a cena da fase também não.
- Correção `port/primalplanet/pckfix.py`: no próprio pck, mesmo tamanho, `path.s3tc=` → `path=` + `;pad` no fim; bytes originais em `project.pck.pckfix.json`;
  `--revert` volta ao SHA-256 original (conferido no PC). O GLES3 do Godot descomprime BC na CPU quando a GPU não tem S3TC.

## Desempenho e lançador
| Teste | O quê | Resultado | Evidência |
|---|---|---|---|
| t7 | `gamedata/override.cfg` `[display] window/stretch/mode="viewport"` | fase 1 a 25–37 FPS (~28; antes ~18), imagem igual; main thread 85% CPU, GPU 15% a 300 MHz | `t7/run.log`, `t7/top-*.txt`, `t7/shot-144.png` |
| t8 | t7 + `perfmax` | 28–45 FPS (~32), main thread 93% a 2016 MHz, GPU 900 MHz 6%, 75 °C | `t8/run.log`, `t8/top-*.txt` |
| es1 | `/roms/ports/PrimalPlanet.sh` lançado do cgroup do ES (`scripts/console/es-launch-test.sh`) | ES para; título → menu → fase 1; Select+Start injetado fecha (exitwatch) e o ES volta; save gravado em `conf/` | `es1/info.txt`, `es1/launcher-log.txt`, `es1/mosaic.png` |

- Conclusão: com `viewport` o jogo fica limitado pela thread principal (lógica + GLES no mesmo núcleo). `perfmax` ajuda pouco (+15%) e esquenta; ficou opcional
  (`PP_PERF=perfmax` em `port.env`).
