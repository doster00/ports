# 16/12/2026 — Fase G: a CPU satura? quem espera quem (RG43H Pro, fase 1, BC_DIAG=0)

Scripts: `scripts/perfcpu.sh` (cpusample), `perfwait.sh` (wchan), `perfrec.sh` (perf -g), `perfsched.sh` (sched_switch/wakeup).
Atenção: até aqui `run-test.sh` rodava **esticado 4:3** (sem `T2_SETTINGS_PATH`); o menu é 16:9 com faixas.
Corrigido no fim da sessão (`console/run-test.sh`, original `.before-aspect`), ainda **não enviado** ao console.

## Resultado
- **Nenhum núcleo saturado.** cpusample (cpu2): núcleos 46/56/47/15%, total 41%. Thread de render/replay ≤60%, principal ~30%.
  sched (s1, 3 s): render 52% em CPU, principal 35%. As duas passam metade do tempo esperando.
- **Thread de giro:** uma thread do jogo é acordada pelo timer ~7.500 vezes/s (nanosleep curto em laço), ~17% de um núcleo e
  ~9 mil trocas de contexto/s. Gasta CPU e esquenta; origem no guest ainda não identificada (svcSleepThread curto?).
- **perf -g na thread de render:** `nvn_render_resources` 7% (varre 4096 texturas/samplers por draw), strcmp/strncmp ~6%
  (getenv por draw), `nvn_pointer`+`accessible` ~5%, driver Mali ~12%.
- **Calor manda:** acima de ~75 °C a GPU cai de 900 para **300 MHz** (thermal-devfreq) e o quadro vai a ~68 ms
  (s1: p50 67, p95 77, máx. 91 ms). Frio, o mesmo trecho fez 45 ms (e1, 20–22 q/s).
- RAM: pico RSS 1,78–1,80 GB; MemAvailable mín. 60–80 MB; zram ~950 MB usados; swap-in 1,2 pág/s (fase parada).

| rodada | mudança | replay CPU ms | quadro ms | obs. |
|---|---|---|---|---|
| cpu2 | base | 29,6 | 63 | 81 °C, GPU 300 |
| e1 | `COTM_RESOURCE_LOOKUP_CACHE=1` | 21,5 | 45 → 68 | 20–22 q/s até esquentar (84 °C) |
| e2 | + `COTM_GL_THREAD=1 COTM_ASYNC_FRAME=1` | — | — | **STOP** `NVN_LC2_ASYNC_STAGE_PROGRAMS_UNQUALIFIED` (só Animal Well) |
| e3 | e1 + binário `NG_GETENV_ONCE` (190 getenv literais lidos 1 vez) | 21,3 | 68 | GPU 300 MHz o tempo todo; sem ganho visível |
| s1 | e3 + `COTM_FRAME_TIMING=1` | 22,1 | 67 (p95 77) | 80 °C, GPU 300 |

## Decisões
- `COTM_RESOURCE_LOOKUP_CACHE=1` vale (−30% de CPU no replay); **não** está no `port.env` ainda.
- Paralelizar o replay (`COTM_ASYNC_FRAME`) exige snapshot de toda leitura do guest (draws indexados, UBO, atlas que o
  jogo escreve no pool); trabalho grande, adiado: a CPU não é o teto agora.
- Binário com getenv em cache: `build/bin/ng-nx` (fonte anterior em `build/native-pipi.before-envcache.tgz`,
  binário anterior `build/bin/ng-nx.before-envcache`). Rodou e3/s1 sem regressão de imagem não conferida por captura.

## Próximo (pedido do usuário, nesta ordem)
1. Frequências fixas (CPU e GPU) abaixo do corte térmico: achar o par que segura sem cair a 300 MHz (ver `port_clocks.py` do Infernax).
2. Resolução em **modo dock** menor (AGG_OPMODE do Aggelos / `pipi_dock_res.h`) — menos pixels para a GPU.
3. Comprimir texturas (meia resolução + 16 bits, `tl2_bc_upload.h` do Torchlight) — RAM e banda de GPU.
4. Identificar a thread de giro (7,5 mil acordadas/s).
