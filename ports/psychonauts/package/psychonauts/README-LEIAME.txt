Psychonauts (2005) para consoles Linux aarch64 (R36S e parecidos, dArkOS) — EM TESTE

O que é: o Psychonauts.exe do PC recompilado para ARM (projeto Psychonauts-nx, Ligux01, licença MIT)
com uma camada própria para Linux (SDL2 KMSDRM + OpenGL ES 3.2). Port: doster00.

O pacote NÃO traz o jogo. Copie o conteúdo da sua pasta do Psychonauts (Steam ou GOG, original, sem
alteração) para:
    ports/psychonauts/gamedata/        (Psychonauts.exe, WorkResource/, *.ppf ...)

Pastas:
    logs/      psychonauts.log (log do jogo), launcher.log, stage.txt, early.txt
    userdata/  saves e configurações (criada pelo jogo no primeiro uso, com o marcador .nx-owner;
               não crie esta pasta à mão: uma pasta sem o marcador é recusada)
    conf/      internal-res: resolução interna "LxA" (padrão 480x360; apague o arquivo ou escreva
                   640x480 para a nativa; degraus menores, ex. 400x300 ou 320x240, também valem)
               small-parts: personagens, objetos e peças do cenário menores que N pixels na tela não são
               desenhados (padrão 24; 0 desenha tudo)
               view-distance: distância de visão (teto do plano distante; padrão 6000; 0 = a original
                   de cada nível; 4000 dobra o fps no acampamento mas some o fundo; 8000 quase original)
               pacing: ritmo da imagem ("vblank" = cada imagem fica um número inteiro de
                   atualizações da tela: no acampamento 10 fps regulares em vez de ~10,5 irregulares;
                   "adaptive" = padrão). O arquivo vazio fps-steady faz o mesmo que "vblank".
               opções por arquivo vazio: fps-steady, no-render-thread, capture-frames,
                   profile-performance, no-affinity
               port.env: variáveis, ex. PSY_CLOCKS=0 (sem modo performance), PSYNX_STRETCH=1
                   (estica a imagem 4:3 em tela larga), PSYNX_ROTATE=0|90|180|270 (força a rotação)
    keepes     (arquivo vazio na pasta) mantém o EmulationStation aberto durante o jogo
    libs/      bibliotecas que faltarem no sistema (FFmpeg 61, OpenAL, Vorbis), se for preciso

Controles (mapa do gamecontrollerdb do dArkOS, por rótulo: o botão marcado A é o A do jogo):
    A / B / X / Y     os mesmos do jogo (as dicas na tela batem com os rótulos)
    Analógicos        andar / câmera;  L1 R1 L2 R2 como no controle Xbox
    Start             pausa;  Select + Start segurados 1 s saem do jogo (volta ao menu)
    Telas com cursor (caderno, menu do cérebro, lista de itens do acampamento):
                      analógico esquerdo ou direcional movem o cursor; A ou L3 clicam; B volta/sai

Tela: imagem 4:3 centrada (no R36S 640x480 ocupa a tela toda). Painel retrato (RG52 Mini, 720x1280
usado deitado): a imagem é girada 270° automaticamente, 4:3 com barras; se sair de cabeça para baixo,
PSYNX_ROTATE=90 em conf/port.env.

Estado (22/12/2026): roda no R36S do título ao acampamento; título 30 fps, ~11 fps com a câmera aberta
no acampamento com a distância de visão padrão (6000; ~8 fps com a original). O limite é a CPU da
thread do jogo, que percorre tudo até o horizonte. Resolução menor que 480x360 não acelera o acampamento (o limite não é a GPU).
Tetos opcionais de clock em conf/port.env: PSY_CPU_MAX=1200000 (kHz), PSY_GPU_MAX=400000000 (Hz).
Controle, som e saves: aguardam confirmação de quem joga. RG52 Mini: NÃO TESTADO (rotação conferida só simulando no R36S).
