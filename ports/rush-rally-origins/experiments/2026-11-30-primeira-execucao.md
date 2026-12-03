# 30/11–01/12/2026 — loader próprio e primeiras execuções no RG43H

Teste = `scripts/cycle.sh` (compila no WSL, envia, `run-test.sh` no console: para ES, roda, kmsgrab, religa ES, volume 0).
Capturas e logs em `captures/t2..t9/`.

## Por que não o esqueleto NextOS (gerado pelo Codex, guardado em `src-nextos-orig/`)
- `so_util.c` só aceita 2 PT_LOAD (a .so tem 5) e não resolve ABS64 de símbolo externo (malloc/free etc.).
- `imports.gen.c` referencia `pthread_*_fake` que não existem no framework; 142 imports sem implementação.
- `android_shim.h`: `struct android_app` sem `ARect contentRect` → campos deslocados; sem AAssetManager (o jogo lê assets).
- `jni_shim.c`: índices da tabela JNI errados (ExceptionCheck em 205; correto 228).
- main.c com "pula instrução no SIGSEGV" (mascara erro) e ganchos do Syberia.

## O que foi escrito (`src/`)
| Arquivo | Papel |
|---|---|
| `elf_loader.c` | carrega N PT_LOAD, RELATIVE/ABS64/GLOB_DAT/JUMP_SLOT, busca por DT_GNU_HASH; símbolo definido na .so nunca é trocado |
| `bionic.c` | diferenças bionic×glibc; resto via `dlsym(RTLD_DEFAULT)` |
| `ndk.c` | ALooper real (poll), AInputQueue a partir do SDL GameController (HAT→DPAD como o Android), AAsset sobre pasta, AConfiguration, ANativeWindow, sensores ausentes, liblog |
| `jni.c` | JavaVM/JNIEnv falsos completos (233 entradas), resposta por nome de método, log de tudo que não conhece |
| `glue.c` | EGL sobre `egl_shim` (SDL) + OpenSL sobre `opensles_shim` (SDL), contador `[fps]` |
| `main.c` | chama `ANativeActivity_onCreate` do glue embutido e simula onStart/onResume/janela/fila/foco; saída com onPause/onStop |

## Execuções
| # | Resultado | Correção |
|---|---|---|
| t1–t2 | `buffer overflow detected` antes de carregar | `realpath` com fortify exige buffer PATH_MAX (era 1024) |
| t3 | .so carregou, 0 imports sem resolução; SIGBUS no wrapper de mutex | objetos pthread bionic têm alinhamento 4 → índice numa tabela (mutex/cond/rwlock/sem) |
| t4 | roda 40 s, ciclo de vida ok, áudio abre; tela preta, nenhum eglCreateContext | — |
| t5 | rastreio EGL: jogo testa `RENDERABLE_TYPE & ES2_BIT` antes de criar contexto | GetConfigAttrib(RENDERABLE_TYPE)=4 |
| t6 | **tela título renderizada** 1024x768; "Touch to start" | — |
| t7 | teclas chegam mas `tratada=0`; diálogo "Controller disconnected" | JNI `RuInputGamepad`: UpdateGamepadsAvailable=1, AssignUnusedDevice(slot0)=1, GetDeviceExists(1)=true, GetAxisIndices |
| t8 | **menus navegam pelo controle** (Game → World Rally → Event) | GetAxisMins/Maxes |
| t9 | log para em 42 s, telas pretas até 118 s, processo vivo | em aberto (ver STATUS.md) |
