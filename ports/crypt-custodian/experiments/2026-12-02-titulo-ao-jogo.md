# 02/12/2026 (sessão 2) — Do título ao primeiro cenário, perf do título, lançador

Binário sem mudança: sha256 `74a53f5ce4400b8e…` (NOBUILD=1). RG43H $CONSOLE_IP.

## Navegação (injeção por evdev, `dist/test/inject.py`)
- O **confirmar é BTN_EAST** ("b" no inject.py) = A do Switch à direita (layout Nintendo). BTN_SOUTH = B do Switch (voltar).
- START no título abriu OPTIONS (CONTROLS/GRAPHICS/GAMEPLAY/AUDIO/BACK) → `captures/menu/sheet.png`.
- Sequência que entra no jogo: `150:b 185:b 200:b 215:b 230:b` → slot 1 "No File Exists" → dificuldade Normal → abertura
  (queda no espaço, ~240–330 s) → efeito de íris (círculo pequeno, é do jogo) → primeiro cenário com HUD e diálogo Pip/Pluto
  que avança com confirmar (`captures/game1..3/sheet.png`). Nenhuma parada nova no log até 500 s.
- Movimento do personagem ainda não visto (os direcionais caíram durante o diálogo).

## Medições
| Ponto | fps (`XX_FPS`) | RSS |
|---|---|---|
| título | 13,3–13,6 | 1,23 GB |
| abertura | ~12 | 1,25 GB |
| primeiro cenário (diálogo) | 11,2–11,5 | 1,36–1,39 GB (pico 1,39) |
Sem swap usado; ~700 MB disponíveis no título.

`perf` no título (t=140, 8 s, processo inteiro, `reports/perf*.txt`): main 42,7% · kernel 22,0% (irq_enable/restore,
setup_rt_frame, rt_sigreturn, futex = sinais e sincronização do runtime) · libmali 20,4% · sdk 8,9% · runtime 3,3% · libc 2,5%.
Quentes em main: 0x1fb7100/0x1fb70f8, 0x2009c84..0x2009cac, 0x1f85c24..0x1f85ec8 (não simbolizados ainda).

## Lançador
`dist/CryptCustodian.sh` (estilo Aggelos.sh, sem AGG_FLUSH_EVERY porque o remendo não foi copiado), instalado em
`/roms/ports/CryptCustodian.sh` (sha256 `fd975a3d…`). Saída: SELECT+START do runtime ou Force Close.

## Próximo
1. doster00 joga pelo ES: confirmar imagem, som, controle (mapa A/B), saves.
2. Ritmo: simbolizar os endereços quentes de main (runner GameMaker) e medir `-g`; testar flush por draw (Mali 20%) e
   o custo de sinais no kernel (22%) uma variável por vez.

## Retorno do doster00 (binário 74a53f5c, pelo lançador)
Imagem boa · som sai com estalo · controles parecem ok (jogar mais) · **save funcionou**.

## Correções de ritmo e som (binários na ordem)
| Binário | Mudança (build.py) | Resultado medido (`XX_FPS`, `AUDOUT_HOST_PROFILE`) |
|---|---|---|
| 6355f7f1 | `CC_AUDIO_LEAD` (padrão 3200): buffer do audout devolvido ao jogo assim que vai ao anel do host | underrun 4% → **0** (estalo deve ter sumido; doster00 ainda não ouviu) |
| 8d35315a | vibração: valor igual ao último aplicado responde sem esperar a thread SDL (`CC_RUMBLE_DEDUP`) | título 13 → 26–29 fps; **fase 11 → 28,5 fps** |
| 75b9cfc4 | `CC_CPU0_EXCLUSIVE` (padrão 1): threads do jogo fora do CPU0, +CPU3 | sem efeito (25,7–28,5) |
| (env) | `XX_VSYNC=0` | sem efeito (28,5) |
| 9e24a642 | `CC_VSYNC_HZ` (diagnóstico) | o jogo **não cria** o relógio de vsync do vi; sem efeito |
| d22e818a | `CC_WAIT_TRACE=1` (diagnóstico) | thread principal: 1 espera/quadro no evento 0x407, **0 ms** (já pronto) |
| **d73cfb7f** | `CC_MAIN_ANYCPU` (padrão 1): thread principal nos 4 núcleos | sem efeito (29,0). **Instalado no console** |

Causa da vibração (perf sched, antes): 95% do tempo bloqueado da thread principal em `hid_rumble_request` →
GameMaker manda SendVibrationValue(0) várias vezes por quadro. Lição geral (ver entrada switch-opengl-runtime-nextos).

## Onde está o teto de ~29 fps (medido, não resolvido)
- `/proc/<tid>/schedstat` na fase (5 s): thread principal **roda 63%, fila 1%, dorme 36%**, ~300 trocas/s (~10/quadro).
  Não falta CPU nem há relógio limitando (sem sleep no guest: `AGG_WAIT_STATS` sleep=0 key=0; eglSwapInterval nunca chamado).
- Onde dorme (perf sched_switch, só estado S, 5 s): 161/339 em `pthread_mutex_lock` dentro de `signal_handler`
  = **mutex global do runtime (kernel_mutex) na entrada das SVCs**; 146 sem símbolo (provável libmali/host); poucos em cond_wait.
- Duas threads do jogo trocam de contexto 3.000–6.000×/s (tids "cc-nx" de 9% e 11% de CPU): suspeita de thread
  girando (yield/sleep curto/polling de condvar) que pega o kernel_mutex a cada volta e atrasa a principal.
  A tentativa de perfilar essas threads (`perf -t a,b,c`) não gerou saída: repetir com `-t` separado ou `-p` + `--sort tid`.
- CPU da principal na fase: main 56% · Mali 19% · kernel 12% · sdk 8%. Mesmo sem a espera, o quadro custa ~22 ms (>16,7):
  60 fps exigirá também cortar CPU (flush por draw do Aggelos para o Mali; custo das SVCs por sinal).
- doster00 sente o jogo "a 0,75x": lógica do GameMaker por quadro → abaixo de 60 fps o jogo fica mais lento.

## Testar mais rápido
Carregamento até o título ~130 s. Dica do doster00: a partir de 60 s mandar "b" (= A do Switch) a cada 3 s:
`IN=""; for t in $(seq 60 3 140); do IN="$IN $t:b"; done; NOBUILD=1 AGG_INPUT="$IN" bash scripts/deploy-test.sh 170`
→ com o save do slot 1, entra na fase (Palace Entryway) por volta de 150 s.
Medição paralela: script `sleep 150; perf …` enviado por scp e rodado num ssh em segundo plano (ver histórico desta sessão).
