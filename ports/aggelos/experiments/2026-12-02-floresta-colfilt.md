# 02/12/2026 (noite, 12): filtro de candidatos de colisão (AGG_COLFILT) na vila da floresta

**Pergunta:** pular os "obstacle" distantes na condição de colisão do motor de eventos devolve fps na floresta?

**O que é o laço 0x81388a0:** função `0x8138710` = condição Clickteam "objeto A colide com objeto B" (oi em `+8`/`+0x14` do parâmetro).
Para cada sujeito (x20), percorre todos os objetos do tipo B (lista ligada, próximo em `+0x1e`), filtra `+0x94` bit 0, camada `+0x9c`,
`+0x90 & 0x230`, e empilha em dois vetores do RunHeader: `rh+0x1ca0` (pares sprite `+0x110`/objeto → teste por máscara `0x811db60`) e
`rh+0x1ca8` (objetos sem sprite → teste de retângulo em `0x815f910`). Depois chama `0x815f910(sujeito, img, x, y, ..., ângulo +0x128, escala +0x120/+0x124)`.
Com 750 "obstacle", cada sujeito empilhava 750 candidatos.

**Patch** (`src/agg/aggelos_shims.h`, `agg_colfilt_install`; `AGG_COLFILT` 0 = desligado (padrão), 1 = ligado, 2 = + estatística):
`0x8138894 ldr w9,[x8,#0x1c]` → trampolim em `0x82ebf30` (sobra do main.text, entre os do prefetch); tipos com ≥ 128 objetos vão para
`agg_colf` (C no host, via ponte asm que preserva x0–x15/x18/x30): lista compacta (obj, x, y, raio) refeita por quadro
(`xx_gl.total_frames`) ou se mudar 1.º objeto/contagem; só candidatos a ≤ raio_sujeito + raio_candidato (|hot|+|tam| do objeto e do
sprite × max(1, escala) + 48 px cada) passam pelas mesmas checagens e são empilhados. Sem capacidade no vetor → caminho original.

**Medição** (R36S $CONSOLE_IP, 1296 MHz, `AGG_PREFETCH` padrão 7, `scripts/console/colfilt-batch.sh '0 2 0 2'` → `floresta-perf.sh`,
mesmo save da vila; binário `30f0aea9…`):

| AGG_COLFILT | layout rh | fps (XX_FPS) | r17 / 6 s | IPC | `agg_colf` no perfil |
|---|---|---|---|---|---|
| 0 | 105f8 | 13,4–13,8 | 49,0 M | 0,21 | — |
| 2 | 105f8 | 14,0–14,5 (uma 13,2) | 32,9 M | 0,23 | 1,9% |
| 0 | 105f8 | 13,0–13,8 | 46,5 M | 0,21 | — |
| 2 | 1004 (outro layout, 1.521 objs) | 11,9–15,1 | 36,7 M | 0,21 | 2,7% |

Estatística: ~50 chamadas/quadro no tipo de 750; 750 → **~9 candidatos** por chamada (~99% descartados); fallback 0; nenhum STOP/crash.
Os trampolins do prefetch do laço 1 (`0x82ebf`) caem de ~460 para ~100 amostras; faltas de L2 −30%.

**Conclusão:** funciona e está correto no que foi medido, mas o ganho é **~+5% (13,6 → 14,3 fps)**: o laço de colisão era só ~12% da
thread no R36S. O resto continua: `0x81618ec` (dentro de `0x8161570`, seleção de objetos, ~9%), laço 2 `0x813b4c0` (~8%), `0x81231c4` (~5%),
Mali ~7%. 30 fps exigiria cortar mais da metade do trabalho: **não alcançável por esse caminho**. Fica desligado por padrão
(colisão não verificada visualmente). Próximo alvo, se valer: `0x8161570` (quem chama e com quantos objetos).
