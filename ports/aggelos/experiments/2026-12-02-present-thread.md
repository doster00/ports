# Apresentação em thread própria (técnica do Crypt Custodian) no Aggelos

- Data e objetivo: 02/12/2026; tirar o `eglSwapBuffers` (Mali espera todo o trabalho enviado) da thread principal e medir o ganho.
- Console / binário: RG43H $CONSOLE_IP; `aggelos-nx` sha256 `81c5e9bd…` (base anterior `01c82d23…`, guardada em `build/bin/aggelos-nx.base-01c82d23`;
  no console o antigo é `bin/aggelos-nx.before-stopflush`, que é ainda mais velho).
- Mudança: `src/agg/agg_present.h` (cópia de `crypt-custodian/src/cc/cc_present.h`, nomes `agg_*`/`AGG_PRESENT_THREAD`) + 4 âncoras em `src/tools/build.py`
  (`SDL_GL_SwapWindow` → `agg_present_post`, include antes de `shim_eglMakeCurrent`, `SDL_GL_MakeCurrent` → surfaceless, `blit` condicionado + init).
  Ligado por padrão; `AGG_PRESENT_THREAD=0` volta ao jeito antigo.
- Reprodução: `AGG_INPUT="40:start 46:b 53:b 60:b 67:b 74:b 81:b 88:right/1.5"`, `scripts/deploy-test.sh 105 "XX_PROF=1 AGG_FLUSH_EVERY=16 AGG_PRESENT_THREAD=<0|1>"`
  (mesma sequência do lançador: título → menus → casa do herói).
- Resultado (cena do jogo, janelas de ~1 s do `XX_PROF`):

| | ms/quadro | fps | swap+blit por quadro (principal) |
|---|---|---|---|
| thread desligada | 33,3 | 30 | 6,5 ms (192+9 ms / 31 quadros) |
| thread ligada | 33,3 | 30 | 0,9 ms (29 ms / 31 quadros) |

  Título: 60 fps nos dois modos. `AGG_PRESENT_STATS`: `waits=0` (a principal nunca esperou a thread).
- Leitura: **o fps não muda** porque o próprio jogo dorme até 33 ms (ver STATUS "Ritmo"); o ganho é ~5,6 ms de CPU livre por quadro na thread
  principal. Isso só vira fps onde a CPU for o limite (R36S, A35 ~2× mais lenta).
- Lição: sem `AGG_FLUSH_EVERY=16` o `run-test.sh` mede 20 fps (50 ms/f) com a thread desligada e 30 com ela ligada, mas a comparação justa é com o flush
  que o `Aggelos.sh` usa.
- Imagem: capturas em `captures/present-on|off/shot-98.rgb` idênticas byte a byte (amostragem); `shot-60` difere só por estar em fade/transição. Sem erros novos no log.
- Limites: não medido no R36S; imagem pode sair até 1 quadro mais tarde (não percebido por captura); o doster00 ainda não jogou esta versão.
