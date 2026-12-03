# 02/12/2026 (noite, 5) — queda de fps da floresta: contagem de objetos e memória

**Pergunta:** a floresta cai para 12–17 fps porque há objetos demais na cena, e esse excesso seria culpa nossa (objetos que deviam sumir)?

**Método (sem mexer no binário):** leitura de `/proc/PID/mem` com o jogo vivo (`scripts/console/objcount.py`, `objdump.py`).
Estrutura tirada do laço quente `main.text+0x1348a0` (endereço 0x81388a0; a base do `main.text` é 0x8004000):
- RunHeader `rh = *(*(0x8587118) + 232)`; `rh+96` = oiList (128 B por entrada, termina em `oilOi(+0) = -1`; `+16` = tipo,
  `+18` = 1.º objeto, `+28` = nº de objetos, nome ASCII por volta de `+0x50`); `rh+7304` = objectList (16 B por número, `+0` = ponteiro).
- Objeto: 664 B (passo de alocação 0x2e0), `+30` = próximo número (negativo = fim); o laço lê `+30`, `+144`, `+148`, `+156` e `+272`.
- A floresta é reproduzida com uma **cópia** dos saves do doster00 em `/tmp/agg-saves-fl` (`T2_SAVE_DIR`), `AGG_INPUT="40:start 46:b 53:b 60:b"`,
  amostra aos ~62 s: o jogo volta na vila da floresta (o ponto de save), a mesma sala que o doster00 jogava.
- Sala leve: jogo novo em pasta de saves vazia, sequência `40:start 46:b … 88:right/1.5`, amostra aos ~95 s (1.ª área externa).

**Resultado (RG43H, binário `81c5e9bd…`/`62f1ee0f…` instalado, CPU 2,016 GHz, DMC 798 MHz):**

| Sala | Objetos | Maior tipo | fps | ciclos/s da thread principal | IPC | faltas de L2/s (r17) | faltas de L2 por quadro |
|---|---|---|---|---|---|---|---|
| Área inicial (jogo novo) | 549 | oi 986: 151 | 30,0 (teto do jogo) | 0,76 G (~38%) | 0,37 | 2,5 M | ~83 mil |
| Vila da floresta (save do doster00) | 1.421–1.452 | **oi 4310 "obstacle": 750** | 15–17 | 1,86 G (100%) | 0,16–0,19 | 6,2 M | **~365 mil** |

- As 750 instâncias de "obstacle" são blocos 32x32 em X 432..4960 e Y −96..1168: a **grade de colisão do nível**, posta no editor. O número não muda
  em 36 s de jogo (o doster00 jogando) nem entre execuções. O 2.º maior tipo é "plateforme 2" (69). **Não há objeto sobrando por culpa nossa.**
- A memória dos objetos fica num mapeamento anônimo comum (`1000000000-106382e000 rw-p`, sem THP): não é memória sem cache nem mapeamento errado do runtime.
- O perfil (`perf record -t`) na vila é o mesmo da sessão do doster00: `0x1348d4`/`0x1348b4`/`0x134950` (~28%), `0x1374c0..0x137584` (~14%), `0x15d8ec` (6%).
- Conta: 365 mil faltas de L2 por quadro × ~150–170 ns ≈ 55–60 ms, que é o quadro inteiro a 17 fps. O motor de eventos percorre a lista ligada
  (eventos × objetos) e, com ~2,6× mais objetos, o conjunto de trabalho passa do L2 do A53: as faltas por quadro crescem 4,4×.
  A cadeia de números salta entre duas regiões de memória (ex.: `0x105f557000 → 0x105f5547e0 → 0x10628ef7e0`), o que anula o prefetch de hardware.

**Conclusão:** limite do A53 (núcleo em ordem e latência da RAM) com o volume de objetos desenhado no próprio jogo; o adaptador não é a causa.
No Switch o A57 (fora de ordem) esconde parte dessa latência. No R36S (A35) a floresta deve ficar pior.

**Se valer tentar ganho (patch no `main`, uma variável por vez):**
1. `prfm` das linhas `+128` e `+256` do próximo objeto logo após ler `+30`, nos laços `0x81388a0` e `0x813b4c0` (trampolim no guest);
   mede-se com o mesmo `floresta-perf.sh` (fps, r17 por quadro).
2. Contar quantas vezes por quadro o laço passa pela lista "obstacle" (quais eventos a percorrem) antes de pensar em cache de resultado; mudar
   a lógica do jogo arrisca a colisão.

Roteiros: `scripts/console/{objcount.py,objdump.py,floresta-perf.sh,floresta-objdump.sh,floresta-mem.sh,sala-leve.sh}`
(rodam como `ark` no console; usam pastas de saves em `/tmp`, nunca a `saves/` do doster00). Captura da sala leve: `captures/leve/`;
floresta: `captures/fl1/`.

---

# 02/12/2026 (noite, 6): prfm do próximo objeto nos laços do motor de eventos

**Patch** (`src/agg/aggelos_shims.h`, `agg_prefetch_install()` chamado no `agg_after_hooks`; asm das variantes em
`src/agg/agg_prefetch-variantes.S`): troca 1 instrução por `b trampolim`; trampolins nos **últimos 256 bytes da sobra zerada do
`main.text`** (0x82ebf00/0x82ebf80; os stubs de TLS ocupam o começo dessa sobra e são instalados antes). Confere os opcodes originais
e que a sobra está zerada; senão para/pula. `AGG_PREFETCH` = máscara, **padrão desligado no código**:
- 1: laço 1, `0x81388a8 ldr x23,[x9,x8]` → lê o objeto, `prfm +144` dele, lê `+30`, acha o próximo na objectList e faz `prfm +24/+144` do próximo (x8/x9 mortos ali).
- 2: laço 2, `0x813b598 ldr x0,[x10,x9]` (lista de selecionados, próximo em `+2`, valores em `x0+[x0+152]`) → `prfm +152` do atual, `prfm +0/+152` do próximo (x9/x10 mortos).
- 4: o 1 também com `prfm +272` do próximo. 8: o 2 com dois objetos de antecedência + `prfm` do bloco de valores do próximo (usa x11, morto).

**Medição** (RG43H, `scripts/console/floresta-perf.sh "AGG_PREFETCH=n"`, agora com `r17` e 6 s de `perf stat`; lote com
`scripts/console/pf-batch.sh`, resumo com `scripts/pf-resumo.py`; saídas em `captures/prefetch/`). Binários: `fc32abc2…` (bits 1/2), `431887bc…` (1/2/4/8, instalado).

**Descoberta que muda a leitura:** o fps é quantizado pelo próprio jogo em múltiplos de 16,7 ms (com folga ele dorme até 50 ms → 20,0 cravado).
E o **layout da memória varia entre execuções**: `rh=0x1003c…` (lento, base 57 ms/quadro, 17 fps) ou `rh=0x105f8…` (rápido, base 49 ms, 20 fps).
A métrica comparável é trabalho por quadro = (2 s − sono)/quadros, no mesmo layout.

| Layout | AGG_PREFETCH | fps | ms de trabalho/quadro | Mciclos/quadro | IPC | r17/quadro |
|---|---|---|---|---|---|---|
| rápido (105f8) | 0 (×2) | 19,8–20,0 | 48,7–49,0 | 93 | 0,19 | 312 mil |
| rápido | 1 | 20,0 | 46,1 | 85 | 0,21 | 363 mil |
| rápido | 2 | 17,7 (oscila 15,9–19,5) | 54,7 | 104 | 0,20 | 375 mil |
| rápido | 3 (×3) | 20,0 | 43,8–44,2 | 78 | 0,23–0,24 | 357–361 mil |
| rápido | **7 (×2)** | 20,0 | **42,7–42,8** | **74** | 0,25 | 368–371 mil |
| rápido | 11 (×2) | 20,0 | 43,0–43,2 | 75 | 0,25 | 354–357 mil |
| lento (1003c) | 0 | 17,0 | 57,2 | 110 | 0,17 | 362 mil |
| lento | 7 | 20,0 | 47,9 | 91 | 0,23 | 485 mil |

(O `2` sozinho caiu num momento de jogo diferente, com mais vozes de áudio; amostra única, não conclusiva.) r17 sobe porque o prefetch também conta como refill: o ganho vem de sobrepor faltas, não de evitá-las.

**Conclusão:** prefetch dá **−12% de trabalho por quadro** (49 → 43 ms) no layout rápido e −16% no lento (17 → 20 fps, uma amostra).
Para 30 fps seria preciso < 33 ms: **não chega**. O resto do perfil é outro código (`0x15d8ec` 7%, `0x11f1c4` 6%, Mali 4%, `0x1348d4` = linha `+272` do laço 1, que o bit 4 só em parte resolve).
Nenhum STOP/crash em 10 execuções (~30 s de floresta cada).
**Estado:** `AGG_PREFETCH=7` ligado no `port.env` do console (anterior: `port.env.before-prefetch`); falta o doster00 jogar a floresta e dizer se sente diferença/algum problema.
Se aprovado, passar o padrão do código para 7. Próximo ganho possível só mudando o que o jogo faz (item 2 acima: quantos eventos percorrem os 750 "obstacle").
