# Primal Planet no RG43H Pro — estado

- Atualizado em: 09/12/2026 (madrugada, sessão autônoma).
- Objetivo: jogo de Switch do usuário rodando no RG43H Pro pelo menu Ports, com imagem, som, controle e saves confirmados por ele.
- Jogo: Primal Planet 1.0.1 (Switch, base `010083A02515A000` v0 + update v65536), NSZ em `<pasta-do-jogo>`.
- **Veredito: viável; jogável por captura.** Engine **Godot 4.4.1** (GDScript compilado, sem C#/GDExtension); o RomFS é só `project.pck`.
  Rota: **pck no runtime Godot 4.4.1 Linux ARM64 do PortMaster** (`godot_4.4.1.squashfs`) + Westonpack `headless noop kiosk crusty_x11egl`,
  `--display-driver x11 --rendering-driver opengl3_es`. O ExeFS/NVN do Switch não é usado (DroidPlay desnecessário).
- Aparelho: RG43H Pro `<ip-do-console>`, dArkOS, 2 GB, libmali g29p1 (GLES 3.2).
- Detalhe e tabela de testes: [experiments/2026-12-09-triagem-e-godot.md](experiments/2026-12-09-triagem-e-godot.md). Lição geral:
  `D:/Projetos/claude/port-knowledge/entries/godot4-pck-switch-on-mali.md`.

## Resultado (separado por tipo de validação)
| Item | Estado | Evidência |
|---|---|---|
| Extração local (NSZ→NSP→ExeFS/RomFS) | ok, NCAs conferem com o CNMT | `scripts/extract.sh`, `gamedata/v65536/` (local, não distribuir) |
| Rodou no aparelho (SSH) | ok: título, menu, introdução, **fase 1 (Stillbloom Grove)** | `experiments/t1`…`t8` (`run.log`, `marks.txt`) |
| Imagem capturada (KMS) | ok, 960x540 centrado (escala inteira 3x de 320x180) | `experiments/t1/shot-20.png`, `t6/mosaic.png`, `t7/shot-144.png` |
| Controle | **por injeção** (evdev): A=305 avança, B (304) segurado 2,5 s pula a introdução, direcional move o personagem. Mapa físico não validado | `t4`, `t6` |
| Desempenho (1.ª fase) | `canvas_items` original 17–26 FPS (~18); **`stretch/mode=viewport` 25–37 (~28)**; + `perfmax` 28–45 (~32), 75 °C. Main thread 85–93% de CPU, GPU 15% → limite de CPU | `t6`, `t7`, `t8` (`run.log`, `top-*.txt`) |
| Memória | RSS ~1,43–1,47 GB (pré-carga de 62 personagens, ~45 s a 1–2 FPS); ES parado; swap ~40 MB | `t*/mem-*.txt`, `t7/top-130.txt` |
| Som | `--audio-driver ALSA`, sem erro no log; **não ouvido** (volume 0) | — |
| Saves | não testado (os testes usam pasta temporária) | — |
| Confirmação do usuário | **pendente** (imagem, som, controle, fluidez) | — |

## Correções (feitas no aparelho do usuário, pelo lançador)
1. **`pckfix.py`** (`port/primalplanet/pckfix.py`): 165 texturas de cutscene só têm `path.s3tc=` no `.import`; no Mali (sem S3TC) o Godot não acha o recurso e a
   carga da 1.ª fase fica infinita (`No loader found for resource … CompressedTexture2D`). Troca no pck `path.s3tc=` por `path=` sem mudar tamanho
   (backup `project.pck.pckfix.json`; `--revert` volta ao SHA-256 original, conferido no PC).
2. **`gamedata/override.cfg`** com `window/stretch/mode="viewport"`: desenha a 320x180 e amplia; ~18 → ~28 FPS, imagem igual. Apague para voltar ao original.

## Instalado no console
- `/roms/ports/primalplanet/`: `gamedata/project.pck` (cópia do dump, com pckfix aplicado; SHA-256 original `c2922aa4…cf04`), `gamedata/project.pck.pckfix.json`,
  `gamedata/override.cfg`, `pckfix.py`, `exitwatch.py`; de teste: `pp-test.sh`, `press.py`, `es-launch-test.sh`, `test-out/`, `es-test/`.
- Lançador `/roms/ports/PrimalPlanet.sh` (fonte `port/PrimalPlanet.sh`): fecha o ES e o religa ao sair (systemd-run, como o Olija), aplica pckfix/override,
  monta os runtimes do PortMaster, saves em `ports/primalplanet/conf`, Select+Start por `exitwatch.py` (nome `godot441.aarch6`). `port.env`: `PP_ARGS`, `PP_PERF=perfmax`.

## Lançador (testado como o menu faz)
- `scripts/console/es-launch-test.sh` lança `/roms/ports/PrimalPlanet.sh` de dentro do cgroup do ES: ES parou (unidade `primalplanet-port` ativa), título aos 25 s,
  menu aos 80 s, **fase 1 aos 140 s** (capturas `experiments/es1/mosaic.png`), RSS 1,47 GB, MemAvailable 427 MB; Select+Start **injetado** →
  `[exitwatch] Select + Start: closing the game`, unidade encerrada e **ES de volta em ≤5 s** (`experiments/es1/info.txt`, `launcher-log.txt`).
- O jogo gravou `pp_save_slot01_progress_fullgame01.save` + achievements em `conf/godot/app_userdata/Primal Planet/` (gravação ok; carregar não testado).
  Esse save de teste foi movido para `conf.teste-20261209/` para o usuário começar do zero.
- Console ao fim: ES ativo, volume 0 (Master/Playback 0%), governador ondemand, sem montagens nem `/tmp/pp-test.*`.

## Threads e qualidade (09/12/2026, em andamento)
- Medido (RG43H <ip-do-console>, `scripts/console/pp-threads.sh`): `base` (viewport) 30–35 FPS (~33) na fase 1. **`rendering/driver/threads/thread_model=2`
  = SIGSEGV na partida** (Godot 4.4.1 + opengl3_es, após o aviso "separate rendering thread is experimental"), descartado. Lote 2 (perf, `wp`, `wpph`, `novs`, `ci`)
  interrompido a pedido do usuário antes de rodar.
- No console agora: `gamedata/override.cfg` = `canvas_items` (resolução original 960x540) para o usuário avaliar a imagem pelo menu;
  `override.cfg.viewport` = o ajuste de ~28–33 FPS (copie por cima para voltar).
- Pedido do usuário: main thread ~100% e imagem de baixa qualidade.
- Projeto original: `threading/worker_pool/max_threads=1`, modelo de render padrão (render na thread principal), física 2D na principal, 30 Hz.
- Texturas do pck: 2.207 WebP **sem perda** (pixel art, filtro nearest) + 165 de cutscene só em DXT5 (com perda, só existem assim no pck; não há o que trocar).
  Capturas t6 (`canvas_items`) e t7 (`viewport`) parecem iguais paradas; diferença esperada só em movimento/rotação/escala (viewport = 320x180 interno).
- Lote pronto: `scripts/console/pp-threads.sh` (variantes `base`, `rt` = `rendering/driver/threads/thread_model=2`, `rtwp` = + `worker_pool/max_threads=4`,
  `rtwpph` = + `physics/2d/run_on_separate_thread`, `ci_rtwp` = `canvas_items` + rt + wp). Copiar para `/roms/ports/primalplanet/` e rodar com o ES livre.

## Próximo
- usuário: abrir pelo menu, confirmar imagem, som, controle físico (A/B, direcional/analógico), Select+Start e save.
- Desempenho: decidir entre ~28 FPS variável e `--max-fps 30` (`PP_ARGS`) para ritmo constante; `PP_PERF=perfmax` dá ~+15%.
- Pacote distribuível: lançador + `pckfix.py` + `exitwatch.py` + LEIA-ME (o usuário põe o `project.pck` do próprio Switch). Nada do jogo no pacote.

Próxima sessão: Sonnet basta (mecânico: pacote + ajustes pedidos pelo usuário).

## Verificação para o RG52 (09/12/2026, só leitura no RG43H, nada testado no RG52)
- O PortMaster troca largura/altura quando o painel é em pé, então o lançador recebe 1280x720 (`--resolution 1280x720`, 4x exato de 320x180). Ok.
- **Rotação não confirmada:** Westonpack `headless` + `crusty_x11egl`. A saída final vem do crusty (libs do sistema), não do Weston DRM. Isso precisa ser visto no RG52. O Level Devil com Weston `drm` precisou de `transform=rotate-270`.
- No console, `gamedata/override.cfg` está em `canvas_items`, que foi teste de imagem. No RG52 isso renderiza 1280x720 (17% mais pixels que no RG43H). Para jogar, use `override.cfg.viewport`.
- Select+Start pelo `exitwatch.py`, que lê evdev, contorna o `guide:b8`/`back:b8` do mapa do RG52.
