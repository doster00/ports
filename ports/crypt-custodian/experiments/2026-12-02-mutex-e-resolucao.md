# 02/12/2026 (sessão 3) — O teto de ~29 fps não era o kernel_mutex: era a GPU em série com o swap

RG43H $CONSOLE_IP. Todas as medidas na fase Palace Entryway (~150–170 s, save do slot 1), entrada
`IN=""; for t in $(seq 60 3 140); do IN="$IN $t:b"; done`.

## 1. Disputa do kernel_mutex (hipótese da sessão 2): DESCARTADA
Diagnóstico novo `CC_SVC_STATS=1` (build.py): por thread do guest, SVCs por número, despertares de `kernel_wait`,
tempo segurando o `kernel_mutex` e espera para pegá-lo, impressos a cada 2 s.

Por 2 s, binário `ff30159f`:
| Thread | prio | SVCs | segura | espera o mutex |
|---|---|---|---|---|
| t0 principal | 44 | 0x21 IPC 465, 0x18 58, 0x17 58 | 36 ms | **8 ms (0,4%)** |
| t1 | 28 | nenhuma (parada num wait) | 0 | 0, mas 4,5–11 mil despertares |
| t2 | 45 | **0xb sleep 5.900** (todos com ns>0) | 18 ms | 9–14 ms |
| t4 | 45 | 0xb 1.700 + IPC 1.930 | 46 ms | 8 ms |

- Toda SVC termina com `pthread_cond_broadcast(&kernel_changed)` (condvar global única) → a t1 acordava 5.600×/s.
  `CC_SLEEP_NOBCAST` (padrão 1, binário `a7d1c697`+): sem broadcast ao sair da SVC 0xb (sleep não muda objeto do
  kernel). Despertares da t1 11,1 mil → 4,5 mil por 2 s, **fps igual** (28,7–29,0). Mantido (inofensivo).
- A principal quase não espera o mutex (8 ms/2 s). Os "161/339 sonos no pthread_mutex_lock" da sessão 2 eram
  contagem de eventos, não tempo.

## 2. Onde a principal dorme (perf sched_switch + DWARF, `-p`, 4 s)
269 sonos da principal: **113 dentro de `eglSwapBuffers` do libmali** (via `SDL_GL_SwapWindow` ← `shim_eglSwapBuffers`),
o resto curtos (mutex do runtime, `mutex_wait` do guest). Obs.: `pgrep -f` pegou o processo errado; usar `pidof`.
`perf report --sort tid` não existe nesse perf: agregar `perf script -F tid,comm,trace` com awk.

`XX_PROF=1` (1280x720): **34,8 ms/quadro, dos quais swap 13,3 ms**. GPU (devfreq) 57% a 900 MHz ≈ 20 ms/quadro.

## 3. Teste que separa vsync × GPU: resolução de render (uma variável, `XX_RENDER_W/H`)
| Render | fps | ms/quadro | swap/quadro | GPU |
|---|---|---|---|---|
| 1280x720 | 29,0 | 34,8 | 13,3 | 57% |
| **1024x576** | **37,5** | 26,7 | 7,4 | — |
| 960x540 | 39,3 | 25,4 | 6,4 | 49% |
39 fps não é submúltiplo de 60 → não é quantização de vsync; o swap do Mali espera a GPU terminar o quadro
(CPU ~19 ms e GPU em série). Capturas: `captures/res960/shot-168.png` (960) e `shot-1024-168.png` (1024), HUD inteiro, nítido.

## Adotado
- `dist/CryptCustodian.sh`: `XX_RENDER_W` = largura do painel (máx. 1280), altura 16:9 → RG43H 1024x576.
  O jogo continua vendo 1280x720 (`AGG_DISPLAY_*`). Instalado (sha256 `32cf064d…`); pelo lançador o **título vai a
  60,0 fps** (antes 26–29). Binário no console `ff30159f` (CC_SLEEP_NOBCAST=1; CC_SVC_STATS só com a variável).

## Próximo
1. doster00 jogar pelo ES e dizer se o ritmo melhorou (fase 29 → 37,5 fps; o jogo anda por quadro, então ~0,5x → ~0,6x de 60).
2. Para 60 na fase: (a) cortar CPU da principal (~19 ms: main 56%, Mali 19%, kernel 12%); (b) entender por que
   o `eglSwapBuffers` (SDL kmsdrm + Mali gbm) bloqueia até a GPU acabar — com CPU e GPU em paralelo daria
   max(19, ~14) ms ≈ 50 fps. Testar `SDL_VIDEO_DOUBLE_BUFFER` e nº de buffers do gbm, uma variável por vez.

## 4. Resolução dinâmica (pedido do doster00: nada fixo por console)
`build.py` (xx_gles.h): sem `XX_RENDER_W/H`, o runtime calcula o render logo que conhece o painel (SDL e fbdev):
maior área 16:9 que cabe, até 1280x720 (RG43H 1024x576; R36S 640x360; tela HD 1280x720). `XX_RENDER_SCALE`
(0.5–1.0, opcional no `port.env`) reduz mais; `XX_RENDER_W/H` explícitos ainda fixam. Lançador e `run-test.sh` sem valores fixos.
Binário `bffa65e5`, lançador `b585b5f6`, instalados.
| Config | render | fps na fase |
|---|---|---|
| auto | 1024x576 (`CC_RENDER_AUTO panel=1024x768`) | 37,3–37,4 |
| auto + `XX_RENDER_SCALE=0.85` | 870x490 | 41,7–42,1 (imagem não conferida) |
