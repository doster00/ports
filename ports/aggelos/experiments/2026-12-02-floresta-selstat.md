# 02/12/2026 (noite, 13): quem chama a seleção 0x8161570 e o laço 0x813b4c0 (vila da floresta, R36S)

**Pergunta:** de onde vêm os ~9% em `0x81618ec` e os ~8% no laço `0x813b4c0`, com quantos objetos, e dá para cortar com segurança?

**Código (lido com capstone em `build/guest/main.text.seg`, base 0x8004000):**
- `0x8161570(oi, &n)` = "selecionar objetos do oi" do Clickteam (34 chamadores, todos condições do motor de eventos).
  Se o carimbo do oi (`oiList+8`) != evento atual (`rh+0x17c`), refaz a lista de selecionados percorrendo **todos** os objetos
  (`obj+2 = obj+0x1e`). oi negativo (bit 15) = **grupo qualificador**: tipos em `*(rh+0xd0)+(oi&0x7fff)+0x1c`, passo 4, fim < 0
  (ramo `0x8161830`; o ponto quente `0x81618ec` é o laço desse ramo).
- `0x813b450` = condição "valor alterável [idx] do oi compara com K"; chama `0x8161570` (em `0x813b474`) e depois o laço `0x813b4c0`
  filtra cada selecionado (`0x81231c0`: entrada de 16 B, tipo +0 = 0 int / 2 double, valor +8).

**Instrumentação** (`AGG_SELSTAT=1`, desligada por padrão, só leitura; `src/agg/aggelos_shims.h`, `agg_selstat_install`):
ganchos na entrada de `0x8161570` e `0x813b450` com trampolins numa página `mmap` própria (a 1.ª livre ≥ 0x1000000; a faixa
0x9000000–0xc000000 estava toda ocupada). Binário de teste `9f90ec7c…`; o R36S voltou ao `30f0aea9…` (`bin/aggelos-nx.before-selstat`).

**Medição** (R36S $CONSOLE_IP, `floresta-perf.sh AGG_SELSTAT=1`, mesmo save, layout `rh=0x105f8…`, por quadro):

| chamador | oi | chamadas | objetos percorridos |
|---|---|---|---|
| `0x813b478` (valor alterável) | grupo `0x8000` | 31,5 | **24.885** |
| `0x8138cbc` (colisão) | grupo `0x8000` | 12,8 (9 refazem) | 7.110 |
| `0x813c068`, `0x8139e1c` | grupo `0x8000` | 3 + 3 | 2.370 + 2.370 |
| outros (oi 0x98, 0x78, 0x40, 0x170, 0xe8…) | tipos pequenos | ~700 | ~8.000 |
| **total "selecionar"** | | | **~51.000** |

Grupo qualificador 0 = 8 tipos, 790 objetos: **750 "obstacle" (oi 4310)** + 22 (oi 78) + 12 (oi 4528) + 6 de 1–2.
A condição dominante é **`grupo0.Valor A = 0`** (idx 0, cmp "=", K 0), 31,5×/quadro: cada chamada refaz a seleção dos 790 e
depois o laço `0x813b4c0` compara os 790. **Todos os 790 têm A = 0 → a condição não descarta nada** (~50 mil acessos a objetos por
quadro para um resultado = "todos"). Depois disso o mesmo evento segue para outra condição sobre os 790 (colisão etc.).

**Avaliação do corte:**
- Pular a condição exige provar que A continua 0 em todo objeto do grupo; o valor pode mudar por ação a qualquer momento e escrever
  nele é inline em várias ações → não há como provar barato sem rastrear escritas. **Corte semântico: não é seguro.**
- Seguro e exato seria só acelerar os dois laços (lista compacta por quadro dos 750 + prefetch com antecedência, como o `AGG_COLFILT`).
  Teto: os dois laços somam ~17% da thread; tirando 2/3 disso → ~+11% (13,6 → ~15 fps). Com o colfilt, ~16 fps. **30 fps continua fora.**
- O peso vem do próprio jogo (grade de colisão de 750 objetos posta num grupo testado por ~45 eventos/quadro); no Switch (A57 fora de ordem
  e 4 GB/s) isso cabe, no A35 não.

**Conclusão:** origem achada e medida; não implementado corte (ganho máximo estimado ~10%, risco médio). Recomendo encerrar a otimização
da floresta no R36S e aceitar ~14 fps nesse trecho (o resto do jogo fica ~90% do tempo a 30 fps, noite 11).
