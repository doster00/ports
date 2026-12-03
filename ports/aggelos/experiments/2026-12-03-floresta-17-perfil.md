# R36S · orçamento de quadro na vila da floresta

Em 03/12/2026, a redução experimental de 750 para 17 blocos do tipo 4310 levou a vila de aproximadamente 15 para 20 FPS. O desenho conservou o custo de 16 ms de CPU por quadro. A maior mudança ocorreu no despacho de eventos.

| Thread principal, ms/quadro | 750 blocos | 17 blocos |
|---|---:|---:|
| Desenho, retorno em `0x814fe08` | 16,1 | 16,2 |
| Eventos, retorno em `0x814fc64` | 36,7 | 11,8 |
| Chamada indireta com retorno em `0x814fc28` | 6,5 | 3,4 |
| Outras pilhas em CPU, incluindo as incompletas | 4,2 | 4,2 |
| Tempo de parede restante, por diferença | ~3 | ~14,5 |
| **Intervalo entre quadros** | **~66,5** | **~50,1** |

Na coluna de 17 blocos, 11,2 dos 16,2 ms do desenho têm a folha da pilha dentro de libmali (11,0 ms com os 750). Isso mede CPU do driver na thread principal. Dentro dos 11,8 ms de eventos, aproximadamente 8,3 ms passam pelo despacho de condições em `0x8160ca8` e 3,4 ms pelo retorno em `0x8160ccc`. Esses subtotais já estão incluídos na tabela. O callback em `0x814fc28` não recebeu nome funcional.

## Coleta

R36S `dArkOSen-r36`, SHA-256 do aggelos-nx em execução `30f0aea9950c02610da90e69f01690a4fbe095aa233db071e28b5eda998246b9`. Save de teste copiado para diretório temporário, 1280×720, apresentação em thread, `AGG_FLUSH_EVERY=16`. Mesmo processo e RunHeader `0x105f8f3000`. A contagem confirmou 750/750 e depois 17/17 na lista. A redução foi feita apenas no processo isolado. O número total de objetos variou com a animação da cena.

Para cada condição, `perf record -e cpu-clock -F 499 -g -t PID -- sleep 12`. Pilhas da thread principal em ordem folha → raiz, classificadas uma vez pelos retornos da tabela (endereços de retorno normalizados para alinhamento de quatro bytes). 5.710 e 4.249 amostras, respectivamente. Estimativa por quadro = amostras / 499 / 12 / FPS, em segundos. FPS de referência aproximados de 15,05 e 19,98 nas janelas. A diferença entre intervalo total e CPU amostrada inclui bloqueios, escalonamento e erro de amostragem. A fila de apresentação registrou zero esperas nas duas janelas de 120 quadros terminadas nos frames 3720 e 3840.

Evidência local em `captures/perfil-floresta-0312/`: `run.log`, `coleta.txt`, `full.stacks`, `short.stacks` e perfis brutos. SHA-256 de `full.data` começa em `99c97471b3979e74` e de `short.data` em `0ace51eaaef0d341`. A resolução de símbolos de kernel foi limitada. O teste não produziu uma correção para instalar.

## Espera da thread principal

Segunda execução com o mesmo save e AGG_WAIT_STATS=1. O kernel não expõe o tracepoint sched_switch. Em duas janelas de 12 s, amostramos /proc/PID/syscall a intervalos pseudoaleatórios de 5–14 ms. Com 17 blocos, 312/1201 leituras em clock_nanosleep (syscall 115), aproximadamente 13,0 ms/quadro, e 8/1201 em futex (~0,3 ms). O próprio guest pediu cerca de um sono por quadro, com média de 12,9–14,1 ms por chamada. Com 750 blocos, 40/1202 leituras em clock_nanosleep (~2,2 ms/quadro) e 5/1202 em futex (~0,3 ms). O restante da diferença está dentro da resolução destas duas coletas independentes. Dados em captures/perfil-floresta-0312/esperas.txt. Ao final: hash instalado conferido, EmulationStation ativo e Playback 30%.
