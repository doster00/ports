# 14/12/2026 — cores variáveis no jardim

## Objetivo

Verificar se um dos três caches host relacionados a estado gráfico causa a variação verde/ciano/vermelho relatada no jardim.

## Configuração

- Console: RG43H Pro, `<ip-do-console>` confirmado pelo usuário, console livre no início.
- Binário instalado: não alterado (o runner usa o binário existente).
- Caches padrão no runner: `COTM_FBO_REBIND_SKIP=1`, `COTM_UNIFORM_PROGRAM_CACHE=1`, `COTM_TEXTURE_PARAMETER_CACHE=1`.
- Runner temporário `scripts/run-test-cache.sh`, SHA-256 `7dc662d0fd8649b2205748542852856e0c176c5045da91950f95b6ca9fb5f12d`; piso de memória configurado para 0. O runner original não foi alterado.

## Resultados

1. Uma primeira tentativa usou o piso padrão de 48 MiB e parou antes do jardim: `T2_MEMORY_FLOOR`, RSS pico 1.797.456 KiB, RAM disponível mínima 59.852 KiB. Não serve para avaliar cores.
2. Corrida com apenas `COTM_FBO_REBIND_SKIP=0` chegou ao jardim. Captura KMS em `captures/live/C-FBO-g.png`: imagem verde normal e HUD correto. Como a variação é intermitente e houve só uma captura, resultado inconclusivo.
3. Ao preparar a próxima corrida, erro de quoting no PowerShell impediu o encerramento controlado da sessão anterior; depois o SSH passou a falhar durante `banner exchange`. Estado final do jogo/ES não foi confirmado.
4. As corridas com `COTM_UNIFORM_PROGRAM_CACHE=0` e `COTM_TEXTURE_PARAMETER_CACHE=0` não foram validadas. Não houve conclusão causal.

## Retomada

Confirmar que o console está livre e o SSH responde; verificar ES ativo, processos, volume (30% com ES ativo), RAM/swap e save. Só então repetir cada cache isoladamente, com piso 0, capturas na mesma posição e confirmação de que a cena permanece no jardim. Conferir cores em movimento para distinguir erro de cache de iluminação/ciclo do jogo.
