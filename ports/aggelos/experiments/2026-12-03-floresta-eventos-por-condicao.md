# 03/12/2026 · R36S · eventos da vila decompostos por condição e ação

Fonte: as mesmas pilhas do perfil pareado (`captures/perfil-floresta-0312/{full,short}.stacks`, binário `30f0aea9…`, 15,05 e 19,98 FPS).
Nenhuma coleta nova, nenhuma mudança no console. Script: `scripts/eventos-por-condicao.py` (capstone sobre `build/guest/main.text.seg`).

Despacho (`0x8160c10`): condição por tabela `blr x8` → retorno `0x8160ca8`; ações por `bl 0x815e7f0` → retorno `0x8160ccc`;
outro caminho (eventos com flag, `0x8160d34`) e o próprio laço ficam em "despacho/outros". Folhas acima de `0x82eb920` são os
trampolins do `AGG_PREFETCH` (corpo dos laços realocado) e contam para a condição que os chamou.

| ms/quadro (thread principal) | 750 blocos | 17 blocos | diferença |
|---|---:|---:|---:|
| Valor alterável compara (`0x813b450`; dominante `grupo0.A = 0`) | 12,7 | 1,8 | 10,9 |
| ↳ refazer seleção do grupo (`0x81618b8`) | 3,8 | 0,2 | |
| ↳ leitura do valor (`0x81231c0`) | 2,9 | 0,5 | |
| ↳ laço de comparação + trampolim | 5,7 | 0,4 | |
| Colide com (`0x8138710`, incl. 4,7 em trampolim) | 7,3 | 0,8 | 6,5 |
| Colisão via grupo (`0x8138cbc`) | 2,6 | 0,1 | 2,5 |
| Condição `0x8139e00` (código 0x44, grupo → `0x813c360`) | 2,3 | 0,6 | 1,7 |
| Condição `0x813c234` | 1,0 | 0,2 | 0,9 |
| Condição `0x813c040` (grupo) | 0,8 | 0,2 | 0,6 |
| Condição com vetor (`0x8138a34`, `new`) | 1,0 | 1,0 | 0 |
| Outras condições | 2,4 | 2,0 | 0,4 |
| **Ações** (`0x815e7f0`; maiores `0x8149530`, `0x815e908`, `0x813f4f0`) | 5,2 | 3,3 | 1,9 |
| Laço do despacho / outros caminhos | 1,4 | 1,8 | −0,4 |
| **Total eventos** | **36,7** | **11,8** | **24,9** |

## Leitura

- Quatro condições sobre o grupo qualificador 0 (790 objetos, 750 blocos) somam **23,6 dos 24,9 ms** que os blocos custam.
  As ações quase não dependem dos blocos (+1,9 ms).
- Mesmo com eliminação total do custo dos blocos, o quadro fica no caso dos 17 blocos: ~36 ms de CPU e sono até 50 ms →
  **20 FPS (quantizado em 60/n)**. Para 30 FPS os eventos precisariam ficar em ≲6 ms (desenho 16,1 + callback 6,5 + outros 4,2 = 26,8).
  Otimizar condições sozinho não chega a 30 FPS.
- Para subir de 15 a 20 FPS com os 750 blocos é preciso tirar ≥ ~16,5 ms (dois terços do custo dos blocos) **sem mudar a semântica**.
  Candidato exato: lista compacta do grupo 0 (invalidação por criação/destruição de objeto) + prefetch com antecedência no
  valor alterável e no "colide com". Não implementado; se for feito, validar com os 750 blocos e colisões completas
  (contagem 750/750 na lista, comparação do resultado de cada condição contra o caminho original no mesmo quadro).

Nenhuma otimização foi aplicada nesta etapa; não houve nada a validar.
