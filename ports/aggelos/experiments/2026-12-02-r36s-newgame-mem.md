# R36S: New Game estoura a RAM — cópia do atlas pelo Mali (02/12/2026, noite 10)

- Console: R36S $CONSOLE_IP (dArkOSen-r36, Mali-G31, 895 MB). Binário anterior guardado em `bin/aggelos-nx.before-glmem` (`85eed942…`).
- Reprodução: `scripts/console/newgame-mem.sh <s> "<env>"` (saves vazios em /tmp, `40:start 46:b …`; amostra a cada 0,5 s
  `VmRSS`, 1.ª linha de `/sys/kernel/debug/mali0/gpu_memory` (páginas de 4 KiB, com sudo) e `MemAvailable`). `inject.py` agora aceita "gamepad" (R36S = "GO-Super Gamepad").

| Execução | pico Mali (páginas) | resultado |
|---|---|---|
| sem mudança | 91.735 / 103.920 (~360–400 MB) | OOM, `EXIT=137` (às vezes já na tela de título) |
| `AGG_GLMEM=1` (contagem) | — | objetos GL vivos só ~42 MB: FBOs 1280x720 (tex RGBA8 + rb D24S8), atlas 2048x2048 RGBA (16 MB) |
| `AGG_TEXSUB_SYNC=2` | 22.188 | passa do New Game ao jogo; RSS máx. 444 MB, MemAvailable mín. 402 MB |
| padrão 2 no código, piso 48 MB (binário `0fd15e89…`) | 24.087 | 95 s ok, RSS máx. 454 MB, MemAvailable mín. 401 MB, `EXIT=143` (fim do tempo) |

Causa: o Clickteam sobe sprites no atlas de 16 MB com `glTexSubImage2D` entre milhares de draws do mesmo quadro; o Mali faz
copy-on-write da textura inteira se ela está referenciada por trabalho pendente. ~65 atualizações num quadro ≈ 1 GB pedido.
Correção (`src/agg/aggelos_glmem.h`, âncora no `build.py` no `shim_glTexSubImage2D`): `glFinish` antes do `glTexSubImage2D` numa
textura ≥ 4 MiB se houve draw desde a última sincronização. ~190 sincronizações em 60 s; fps do jogo na abertura 19–30 (ainda não
comparado com antes, que não chegava lá). `AGG_TEXSUB_SYNC=0` desliga, `=1` só glFlush (não testado), `AGG_TEXSUB_MIN_KB` muda o limiar.
