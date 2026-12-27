# 16/12/2026 — Fase H: clocks fixos, dock, texturas, thread de giro (RG43H Pro, fase 1)

Uma variável por rodada. Todas: `run-test.sh` em **16:9** (`T2_SETTINGS_PATH`, enviado nesta fase; md5 `e47131ee…`),
`COTM_RESOURCE_LOOKUP_CACHE=1` (agora no `port.env`), `BC_DIAG=0`, injeção até a fase 1, 480 s, início ≤60 °C.
Script: `scripts/clk.sh <tag> "<VARS>"` + resumo por minuto `scripts/clksum.py` (q/s, temp, GPU/CPU MHz, RSS).
`run-test.sh` novo: `NG_CPU_KHZ`/`NG_GPU_HZ` fixam o máximo (governor performance) e restauram na saída; o `rss-*.log`
traz `temp=`, `gpu=`, `cpu=` por segundo. Originais no console: `run-test.sh.before-aspect-clocks`, `port.env.before-lookup`.

Térmico do RG43H (RK3562): zona `soc-thermal`, governor `power_allocator`, trips 75 (passivo), 85, 115 °C.
Dispositivos de resfriamento: `thermal-devfreq-0` (GPU, 7 passos) e `thermal-cpufreq-0` (8 passos).

## Binário
- `d502187c…` (h1 em diante): + dock com offsets do NG, + `NG_SLEEP_WHO`, + `NG_SLEEP_MIN_NS`; todos desligados por
  padrão (mesmo comportamento do anterior). Anterior no console: `bin/ng-nx.before-h`; local `build/bin/ng-nx.before-dock`.

## Rodadas

| tag | variável | q/s por minuto (1→7) | temp máx | GPU | RSS / MemAvail mín |
|---|---|---|---|---|---|
| h0 | base (fábrica: GPU 900, CPU 2016) | 25,5 18,9 17,6 17,6 16,6 16,4 16,2 16,0 | 81,7 °C | 300 MHz a partir do 2.º min | 1721 MB / 57 MB |
| h1 | `NG_CPU_KHZ=1416000 NG_GPU_HZ=700000000` | 23,4 18,3 19,5 **20,3 20,3 20,3 20,3 20,3** | 75,0 °C | 700 fixo, sem corte | 1738 MB / 96 MB |
| h2 | `NG_CPU_KHZ=1200000 NG_GPU_HZ=800000000` | 25,3 16,6 18,2 18,6 18,6 18,6 18,6 18,6 | 72,3 °C | 800 fixo | 1709 MB / 67 MB |

Passo 1: **h1 (CPU 1416 / GPU 700) é o melhor par**: +25% sobre a base e sem corte térmico em 8 min. CPU a 1,2 GHz já
limita (replay). Base dos passos 2–4.

| tag | variável (sobre h1) | q/s por minuto (1→7) | temp máx | RSS / MemAvail mín |
|---|---|---|---|---|
| h3 | `PIPI_DOCK=1 PIPI_DOCK_W=960 PIPI_DOCK_H=540` | 24,1 19,1 20,0 **20,9 20,9 21,0 20,9 20,9** | 75,0 °C | 1739 MB / 84 MB |
| h4 | `NG_SLEEP_WHO=1 NG_SLEEP_MIN_NS=1000000` | 26,5 18,4 20,0 **20,5 20,4 20,5 20,4 20,4** | **72,3 °C** | 1735 MB / 59 MB |

**Cena medida:** as capturas de h3 (`runs/h3/*.png`) mostram que, ao fim da injeção, o jogo fica no **diálogo inicial da
fase 1** (Jô Hayabusa, mesmo cenário de floresta/chuva da fase). Todas as rodadas h0–h4 mediram essa mesma cena, então
comparam entre si; jogando, o número pode ser outro. Próxima rodada: mais "b" depois dos 160 s para fechar o diálogo.

## Passo 2 — dock
`PIPI_DOCK_RES 960x540` aplicado (4 MOVZ conferidos). O jogo já tinha 7 alvos 960x540 em portátil; o dock trocou só os
4 de 1280x720. Ganho +3% (20,9 x 20,3), perto do ruído. Imagem ok por captura (diálogo com texto nítido). Não adotado.

## Passo 3 — texturas (analisado, não medido)
Censo (h1, `NVN_TEXTURE_REAL`): RGBA8 0x25 945 criações / 361 MiB acumulados (quase todas com flag 0x8
`COMPRESSIBLE`, 256x256, 128x256, 256x512…); ASTC 4x4 0x79 706 / 114 MiB; BC (0x42/0x44) só 12, pequenas.
- ASTC já sobe comprimido para a Mali (1 B/px): 16 bits **dobraria** a memória; meia resolução exigiria decodificar ASTC
  na CPU (não temos decodificador).
- `tl2_bc_upload.h` e o `BC_TEX_HALF_BC` já presente (BC patch 71) só pegam BC → efeito nulo aqui; rodada não feita.
- O que poderia render: RGBA8 enviadas pela CPU → meia res. + 5551/565/4444. Antes, provar quais 0x25 nunca são alvo de
  render (flag `COMPRESSIBLE` costuma ser RT no NVN); reduzir RT pela metade quebra a imagem.

## Passo 4 — thread de giro (identificada)
`NG_SLEEP_WHO thread=0x6 … name=Job.Worker 0 … lr=main+0x7695f8 <- main+0x76a808 <- main+0xbdec10`; thread 0x7 =
`Job.Worker 1`; também `UnityGfxDeviceWorker` (0x1d, `lr=main+0x768bb4`). Prioridade 0x2c, núcleo 1. Causa:
`use-sleep-for-yield=25` do `boot.config`. `NG_SLEEP_MIN_NS=1000000` foi para o `port.env` (q/s igual, −2,7 °C).
Contagem de trocas de contexto (`scripts/ctxsw.sh`) não gravou nesta rodada; refazer junto da próxima.

## Decisões
- Adotado no `port.env`: `COTM_RESOURCE_LOOKUP_CACHE=1`, `NG_SLEEP_MIN_NS=1000000`.
- Clocks 1416/700: ainda só no `run-test.sh`; falta pôr no launcher do menu (fixar e restaurar na saída).

## Thread de giro (item 4) — identificada pela fonte
- Log s1: threads guest **0x6 e 0x7** (6.ª e 7.ª criadas, handles 0x42e/0x42f, entrada comum `sdk+0x144a50` do nn::os)
  chamam `svcSleepThread(0x61a8 ns = 25 µs)` em `sdk+0x170054`, >1 milhão de vezes numa rodada.
- Causa: `Data/boot.config` do jogo tem **`use-sleep-for-yield=25`**: o Unity (job workers / gfx jobs) troca cada yield
  de espera por sono de 25 µs. No Switch é barato; no Linux cada sono vira um acordar do timer (~7.500/s, ~17% de um núcleo).
- Diagnóstico `NG_SLEEP_WHO=1` (nome da ThreadType + cadeia de retorno no 4096.º sono curto) e remédio opcional
  `NG_SLEEP_MIN_NS` (sono curto vira o mínimo) — resultados abaixo.
