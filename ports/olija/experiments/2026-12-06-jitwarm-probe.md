# jitwarm com probe de construtores estáticos (Unity 2020.3 Mono armv7)

- Data e objetivo observável: 06/12/2026. Reduzir as travadas de ~8–10 s nas trocas de cena do Olija no R36S.
  O t34 (amostrador `UA_HITCH_TRACE`) apontava JIT (`mono_method_to_ir`), e o jitwarm deixava 1822 métodos de fora
  ("static constructors: no probe for this runtime").
- Console, firmware, backend e hash: R36S <IP do console>, dArkOS; APK `8d3e2abe…`; ua_host original `894348ee…`
  (guardado como `/roms/ports/olija/ua_host.before-probe` e `~/gk/portmaster-unity/runtime/host/out/ua_host.before-olija-probe`);
  ua_host com probe `2e15da2a…` (clone `~/gk/portmaster-unity` 0962e170 + mudança local em `runtime/host/jitwarm.{c,h}`,
  originais `*.before-olija-probe`).
- Como reproduzir: `r36s-test.sh 360 tNN 0` com `INJ="190:start 200:a 210:a 220:a"` e
  `PORTENV="UA_HITCH_TRACE=2000 UA_JIT_LOG=1 [UA_JIT_WARM_CHECK=1] [UA_JIT_WARM_THREAD=1]"`. Análise:
  `python jitsum.py captures/tNN/log.txt` (cruza `[hitch]` ≥1 s com `[jit] N methods, X ms of a Y ms frame`).
- Hipótese: as travadas de troca de cena são JIT; com o probe, o jitwarm compila os 1822 métodos antes e a travada cai.
  Refutação: `UA_JIT_LOG` mostrar pouco JIT dentro das travadas grandes.

## O que mudou no ua_host (jitwarm.c)
1. `probe_2020_3` / `ran_2020_3`: em `libmonobdwgc-2.0.so` do Unity 2020.3.21f1 armeabi-v7a, `mono_runtime_class_init_full`
   (0x367b1c) começa com `ldrsb r0,[vt,#0x19]; cmp; beq` = `MonoVTable.initialized` no byte 0x19. O probe confere o
   endereço e um FNV-1a dos primeiros 0x5c bytes (`0xc3d85abf`); fora disso fica desligado. `UA_JIT_WARM_PROBE=0` desliga.
2. `JITWARM_CALL_CCTORS`: no Mono 6, o inliner roda o `.cctor` de classe `beforefieldinit` de qualquer callee pequeno
   que ele inline, desde que a vtable já exista (`mono_method_check_inlining`). O próprio probe cria vtables. Por isso todo
   callee inlinável (IL ≤ 20 bytes ou AggressiveInlining, sem NoInlining) tem a classe conferida e o corpo percorrido,
   até profundidade 10.
3. `UA_JIT_WARM_CHECK=1` também no Mono 6 (`mono_profiler_set_method_begin_invoke_callback`): conta `.cctor` executados
   dentro de compilação adiantada.
- `test_jitwarm` (19 casos) passa (WSL x86, gcc).

## Resultado (mesmas condições, 360 s)
| Teste | jitwarm | Compilados antes | Esperando cctor no fim | cctor dentro do warm | 1ª carga (travada / JIT nela) |
|---|---|---|---|---|---|
| t35 | original (sem probe) | 1031 | 1826 | — | 8644 ms / 2316 ms |
| t36 | probe, UnityMain 4 ms/quadro | 1501 + 700 depois | 225 | **0** | 7864 ms / 1651 ms |
| t37 | probe, `UA_JIT_WARM_THREAD=1` | 1477 + 784 depois | 230 | **0** | 7570 ms / 1600 ms |

- **As travadas de troca de cena NÃO são JIT.** `UA_JIT_LOG` (t35): 8,5 s aos 101 s → 2 ms de JIT; 8,5 s aos 153 s → 252 ms;
  10,6 s aos 254 s → 232 ms; 30 s aos 319 s → 0; 10 s aos 351 s → 39 ms. Só a 1ª carga (~75 s) tem ~2,3 s de JIT.
  O amostrador do t34 superestimava o JIT porque, nas travadas sem JIT, quase não sai amostra (3 a 15 em 8 s).
- O probe tira ~0,7–1 s da 1ª carga (2316 → 1600–1650 ms de JIT). Nas outras trocas não muda nada (não havia JIT).
- `UA_JIT_WARM_THREAD=1` não ganha nada além disso. No t37, um quadro aos 152 s teve 3,5 s "de JIT" em 58 métodos.
- Uma única "compilação" de 1,2–3,3 s aparece em todas as execuções, cada vez num método diferente
  (`MParticlesType:onCreate`, `MonoProperty:CachePropertyInfo`, `MKeyboard:OnKeyCodePressed`, `MLayout:createGlobalNonWorlds`).
  Isso não é custo de compilar: é uma parada (GC do Boehm ou página) que cai dentro da compilação.
- Imagem: capturas do t36 normais (`captures/t36/grid.png`: carregamento, título com New Game, introdução).

## Decisão
- Fica o ua_host com probe no console (`/roms/ports/olija/ua_host` = `2e15da2a…`), com jitwarm em UnityMain (padrão).
  Reversão: `cp ua_host.before-probe ua_host` ou `UA_JIT_WARM_PROBE=0`.
- `UA_JIT_WARM_THREAD=1` e `UA_JIT_WARM_DEFER=0` não foram adotados. DEFER=0 nem foi testado: rodaria `.cctor` fora de
  hora e o probe já tira quase tudo da espera.

## Limites e próximo teste
- Uma execução por configuração; a variação entre execuções fica em ±0,5 s nas travadas.
- Próxima hipótese para as travadas de 8–10 s: parada global do GC (Boehm para todas as threads, e o amostrador fica
  quase sem amostra). Teste que separa: registrar início e fim de cada GC (`mono_profiler_set_gc_event_callback`) e cruzar
  com `[hitch]`.
- A travada de 30 s (319 s no t35, 318 s no t36, 354 s no t37): 97 de 200 amostras em `Material.SetTexture` (set_mainTexture)
  e 98 "no answer". O swap não mexe nesse instante. Hipótese: espera no driver Mali/GL.
