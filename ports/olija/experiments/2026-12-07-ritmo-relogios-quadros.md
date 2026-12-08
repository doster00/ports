# Ritmo de 30 fps, relógios fixos e tempo de cada quadro na fase (t38–t39)

- Data e objetivo: 07/12/2026. O usuário sente engasgo **durante a fase** (fora das trocas de cena). Medir o tempo de cada
  quadro marcando GC, falta de página/swap e temperatura; testar `targetFrameRate=30` e os relógios do port Infernax.
- Console: R36S <IP do console> (dArkOS, RK3326). APK `e8b08f25…` (todos os patches + item (i)); ua_host `d879dc76…`
  (probe do jitwarm + `UA_FRAME_LOG`). Antes: APK `8d3e2abe` (`Olija.apk.t38-8d3e2abe`), ua_host `2e15da2a`
  (`ua_host.before-flog`), launcher `olija/Olija.sh.before-clocks` (no console e em `port/`).
- Como reproduzir: `scripts/run-t.sh <tag> "<PORTENV extra>"` (espera ≤62 °C, 420 s, mesma injeção: Start/A até a fase,
  andar a partir de 300 s). Análise: `python scripts/framesum.py captures/<tag>/frames.txt 250 420 33.3`.

## O que mudou
1. **Patch (i)** em `patch/olija-input.cs`: `MLoader.Awake`/`MLoader.Update` (que põem `vSyncCount=1` a cada quadro) chamam
   `MLoader.OlijaVsync`; `SCS_LimitFramerate.Update` passa o 60 por `OlijaRate`. `OLIJA_FPS` lido **ao rodar** (padrão 30):
   >0 = `vSyncCount 0` + `targetFrameRate N`; `OLIJA_FPS=0` = como o jogo fazia. `OLIJA_FPSPATCH=0` não insere nada.
   O jogo anda por `Time.deltaTime` (`MRuntime.logicPreChangeLayout`), então 30 fps não muda a velocidade.
   Log confirma: `[host] frame rate 30 fps (the game's targetFrameRate 30, vSyncCount 0; UA_FRAME_RATE=desktop)`.
2. **Launcher** `port/Olija.sh`: `port_clocks.py` (cópia sem mudança de `Downloads/INFERNAX.zip` → `infernax/port_clocks.py`,
   sha256 `0c85246c…`) — `start` antes do jogo, `guard $$` em segundo plano, `restore` ao sair e no `trap EXIT`
   (+ `trap 'exit 143' TERM INT HUP`). No R36S: DDR fixa 666 MHz (antes `dmc_ondemand` 528–786), GPU 520 (antes
   `simple_ondemand` 400–520), CPU `performance` (máx 1296, o script não passa disso). `OLIJA_CLOCKS=0` desliga.
   Restauração conferida: `relógios antes` = `relógios depois` em `captures/t38/info.txt`.
3. **ua_host** `UA_FRAME_LOG=<arquivo>` (`runtime/host/frames.c` no clone, original `frames.c.before-olija-flog`,
   binário anterior `out/ua_host.before-olija-flog`): linha `F <s> <ms> <gc>` por quadro e `S` a cada 50 ms
   (majflt do processo, pswpin do sistema, temperatura, CPU/GPU/DDR). `/proc/self/io` **não existe** no kernel do R36S
   (sem `TASK_IO_ACCOUNTING`): leitura de arquivo só aparece como falta de página.
4. `scripts/r36s-test.sh`: anota relógios antes/depois, espera o launcher terminar antes do `perfnorm`, recolhe `frames.txt`.

## Resultado (fase 250–420 s, andando; mesma injeção)
| | t38: 30 fps + relógios | t39: como antes |
|---|---|---|
| fps / mediana | 29,6 / 32,8 ms | 27,8 / 35,0 ms |
| p90 / p99 / pior | 37,6 / 54,9 / 266 ms | 40,5 / 60,4 / 321 ms |
| quadros > 50 ms | 79 (1,6%), +3,0 s | 130 (2,8%), +4,5 s |
| variação entre quadros seguidos (p90) | 7,9 ms | 9,6 ms |
| GC na fase | 0 | 0 |
| quadros > 50 ms com swap-in na janela | 41 de 79 | 60 de 130 |
| temperatura | 78–84 °C (≥82 °C 19% do tempo) | 78–85 °C (15%) |
| CPU em 1008 MHz (estrangulada) | 29% do tempo | 55% |
| GPU em 400 MHz | 81% (guarda térmica desde 82 °C, nunca voltou) | 72% (térmica do kernel) |

- **Nesta fase o jogo não passava de ~28 fps** mesmo sem limite (o "40–45 fps" do STATUS era outra cena/console frio).
  Com vsync 1 e quadros de 30–40 ms o ritmo alterna 1–2–3 vblanks; o limite em 30 deixa mais regular.
- **Nenhum GC na fase.** Os 6 GCs do log ficam todos na carga inicial (6,5–73 s, quadros de 0,7–7,5 s, ~16 s ao todo).
  As travadas de 8–10 s nas trocas de cena (100, 151, 240–247 s) **também não têm GC**. Hipótese "GC do Boehm" descartada
  para as trocas; elas têm muito swap-in (majflt 4,5 mil → 20,6 mil em 227–248 s no t38).
- Metade dos quadros > 50 ms da fase traz páginas da zram (swap 328 MB, RSS ~575 MB). O resto não tem marca: candidato
  é estrangulamento térmico (CPU cai para 1008 MHz, GPU para 400 MHz a ~80 °C).
- O R36S sai de 62 °C e passa de 77 °C em 30 s de carga; a fase inteira roda a ~80 °C nos dois testes.
- Imagem do t38 normal (`captures/t38/grid.png`: fase, personagem andando).

## Limites
- Uma execução de cada; t38 muda duas coisas (30 fps e relógios). Separar: `OLIJA_CLOCKS=0` sozinho (30 fps sem relógios).
- pswpin é do sistema inteiro (1–3 páginas podem não ser do jogo); a marca "swap" é indício, não prova.

## Decisão
- Fica no console o padrão novo (30 fps + relógios). Para comparar: `OLIJA_FPS=0` e/ou `OLIJA_CLOCKS=0` em
  `/roms/ports/olija/port.env`. Reverter tudo: `Olija.apk.t38-8d3e2abe`, `ua_host.before-flog`, `olija/Olija.sh.before-clocks`.

## Depois: velocidade do jogo (t40–t43) e patch (j) — 07/12/2026
- usuário jogando com 30 fps + relógios: "tá engasgado" (sem mudar nada) e "parece em 0,5x"; depois: "esse jogo nunca foi
  rápido". Leitura ao vivo: 28–29 fps, CPU 1008 MHz (o kernel do R36S estrangula a partir de 70 °C; trip points 70/85/115 °C),
  GPU 400 (guarda do port_clocks a 82,7 °C), 9 MB livres, swap 366 MB, `vmstat` bi ~1–1,5 MB/s (páginas relidas do cartão).
- Código: `MLoader.Update` lê entrada e chama `MRuntime.tick` (só lógica) + `latetick`; `getDt` = `Time.deltaTime` sem
  limite (`minimumFramerate` 30 só no `dtl` intermediário, sobrescrito). Comportamentos usam dt; event sheets (dados) não
  dá para ler, podem ser por tick. Scripts: `scripts/fieldrefs.sh`, `scripts/dtrefs.sh`, `scripts/ilrange.sh`.
- `scripts/run-walk.sh` (t40/t42 15 fps, t41/t43 30 fps): o direcional injetado não move o personagem na fase → andar não
  medido. Indício: com 15 fps a entrada na fase atrasou ~37 s (t40 291,7 × t41 254,4; t42 283,4 × t43 249,9 s).
  Capturas: `captures/walk-t40-t41.png`, `captures/walk-t42-t43.png`.
- Patch (j) em `patch/olija-input.cs` (lógica a 60 Hz por passos, `OLIJA_LOGICHZ`/`OLIJA_MAXSTEPS`): APK `4b542f0e` gerado
  no WSL, **não enviado nem testado** (parado a pedido do usuário). Console segue com `e8b08f25`.
