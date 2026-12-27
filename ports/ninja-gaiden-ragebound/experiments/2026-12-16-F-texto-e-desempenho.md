# 16/12/2026 — Fase F: texto e desempenho (RG43H Pro, <ip-do-console>)

## Texto (resolvido, conferido por captura: runs/t5, runs/t6)
1. 7 shaders novos da sessão do usuário + 2 de menu-test importados (catálogo 54 reais). Zerou `placeholder=`, **não** trouxe o texto.
2. Atlas Alpha8 = R8 com swizzle 0,0,0,R; wrappers R8 desligados em GLES3 (`BC_WRAPPERS_OFF`) → swizzle nativo ES3
   em `nvn_render.h` (`NG_NO_R8_SWIZZLE=1` desliga). Texto aparece, embaralhado.
3. Atlas que o jogo escreve direto no pool (flags 0, pool 0x24) está em block-linear (GOB 64x8, até 16 GOBs);
   o refresh lia linear → `ng_r8_deswizzle` em `nvn_textures.h`, só se o host não escreveu linear (`ng_host_linear`).
   `NG_NO_R8_DESWIZZLE=1` desliga. Prova offline: atlas SDF íntegro (runs/t4/r8/bl-802.png).

## Desempenho na fase 1 (BC_DIAG=0, scripts/perf.sh)
| rodada | finish ms | replay ms | quadro ms | q/s | GPU |
|---|---|---|---|---|---|
| sessão do usuário | 22 | 51 | 69 | 13–14 | ? |
| p-base (quente) | 54 | 84 | 100 | 10,1 | 300 MHz, 82 °C |
| p-flush `MOMO_SUBMIT_FINISH=0` | 0,7 | 32 | 70 | 14,3 | 300 MHz, 84 °C |
| t6 pelo menu, flush no port.env | — | — | — | 14,1–14,4 | partiu de 70 °C, fim 83 °C |

- `performance` não segura 900 MHz: acima de ~75 °C o `thermal-devfreq` reduz a GPU (visto em 300).
- Adotado `MOMO_SUBMIT_FINISH=0` no `console/port.env`.
- **Ainda 14 q/s: o "pulo" continua.** Replay ~30 ms de CPU + ~38 ms fora dele, em série.
- Próximo: `T2_GPU_PIPELINE=1` (replay em paralelo com o jogo); parava com `NVN_COMMAND_REUSE_BEFORE_COMPLETION` (c9).

## Gargalo (em aberto; interrompido a pedido do usuário)
- Suspeita do usuário: algo satura a CPU. **Não confirmada nem descartada.** O único `top -H` (uma leitura) deu no máximo
  64% de um núcleo por thread e ~54% ocioso; não serve como prova. Os ~38 ms fora do replay não foram separados.
- `scripts/cpusample.sh` (CPU por núcleo e por thread em 20 s, usuário x kernel, trocas de contexto, swap) está pronto e
  **ainda não rodou** (a rodada `cpu1` foi interrompida antes da amostra). Rodar no console aos ~195 s da fase.
- Olhar também: kernel alto/trocas de contexto (lição do condvar do Pipistrello) e swap (~920 MB usados durante a fase).

