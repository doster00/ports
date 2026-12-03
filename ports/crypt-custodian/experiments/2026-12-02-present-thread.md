# 02/12/2026 (sessão 4) — Apresentação em thread própria: fase 37,4 → 56 fps

RG43H $CONSOLE_IP, fase Palace Entryway (save do slot 1), entrada `IN=""; for t in $(seq 60 3 140); do IN="$IN $t:b"; done`,
render automático 1024x576. Uma variável por teste.

## 1. GPU fixa em 900 MHz (governador `performance` em vez de `simple_ondemand`): DESCARTADO
37,6 fps, swap 7,4 ms/quadro, igual ao normal. O clock não importa (o governador já sobe a 900). Governador restaurado.

## 2. Ocupação real (sysfs a cada 1 s, 20 amostras)
GPU `load` ~51% a 900 MHz (`utilisation` do kbase 47–58%) ≈ **13,6 ms de GPU por quadro de 26,6 ms**; DDR (dmc) ~40% a 798 MHz.
→ não há limite de GPU: com CPU e GPU em paralelo daria ~50 fps.

## 3. Swap adiado na mesma thread (`CC_DEFER_SWAP`, swap do quadro N-1 no início do swap N, blit N só com glFlush): DESCARTADO
37,2 fps, swap continua em 7,4 ms/quadro (binário `bbac310f`). Removido do build.py.

## 4. Em que o swap dorme (perf `raw_syscalls` 3 s, `scripts/console/sysprobe.sh`)
Principal (77% CPU): `futex` 788 ms em 3 s (≈7 ms/quadro). A thread `mali-cmar-backend` fica em `ppoll` (eventos da GPU)
e `ioctl`. Ou seja, o `eglSwapBuffers` do libmali espera **todo o trabalho enviado pelo contexto** terminar, não só o
quadro da janela. Por isso adiar o swap no mesmo contexto não muda nada.

## 5. Thread de apresentação (`src/cc/cc_present.h`; padrão ligado, `CC_PRESENT_THREAD=0` desliga)
- Contexto do jogo fica **sem superfície** (`EGL_KHR_surfaceless_context`, presente no libmali) e desenha no FBO do jogo
  com **duas texturas de cor alternadas**.
- No swap do jogo: `glFenceSync` + `glFlush`, entrega a textura à thread, troca a cor do FBO para a outra textura.
  Só espera se a thread ainda estiver com o quadro anterior.
- Thread: contexto compartilhado atual por `SDL_GL_MakeCurrent` (o `SDL_GL_SwapWindow` do SDL2 recusa janela que não é
  atual na thread), `glWaitSync` (espera na GPU), blit com faixas, `SDL_GL_SwapWindow`.
- `shim_eglMakeCurrent` passa a religar o contexto do jogo sem superfície (a janela é da thread).

| Binário | Config | fps na fase | ms/quadro | espera da principal |
|---|---|---|---|---|
| `bffa65e5` | swap na principal | 37,4 | 26,7 (swap 7,4) | — |
| `cfdd1ae6` | `CC_PRESENT_THREAD=1` | **56,0–56,5** | 17,7 | 1–2 esperas a cada 120 quadros (~1 ms) |
| `155b12cc` | padrão (ligado) | 56 parado; 48–56 andando e trocando de sala | | |

Imagem: `captures/present-thread/shot-168.png` igual à referência `captures/res960/shot-1024-168.png`;
`captures/present-thread2/shot-155.png` (sala de cima, raios de luz) e `shot-160.png` (volta) corretas. Título 60 fps.
Log sem erros novos. Latência: +1 quadro no máximo (a thread apresenta enquanto o jogo já faz o próximo).

## Instalado
`/roms/ports/cryptcustodian/bin/cryptcustodian-nx` = `155b12cc`. Lançador `b585b5f6` sem mudança.

## Próximo
1. doster00 jogar e dizer do ritmo (e se percebe atraso de controle; não deve).
2. Teto agora é a CPU da principal (~17,7 ms/quadro); faltam ~1 ms para 60 parado, mais andando.
   `XX_RENDER_SCALE` já não ajuda muito (a GPU não é o limite).
3. Mesma técnica serve para o Aggelos e outros ports do runtime 20XX/NextOS que usam SDL kmsdrm no Mali.
