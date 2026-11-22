# Monster Hunter Tri (port R36SPORTSBR) no RG52 Mini

Launcher ajustado para o RG52 (painel vertical 720x1280, dArkOS). Os arquivos do jogo NÃO estão aqui (nem rom.rvz, nem disc/).

`Monster Hunter Tri.sh` = launcher do R36S + 2 blocos marcados:
1. **Rotação**: se `fb0/virtual_size` é mais alto que largo, usa o SDL3-sobre-SDL2 do firmware (`/opt/sdl3-shim`, via `SDL3_DYNAMIC_API` e `SDL3SHIM_SDL2_LIB`), cujo SDL2 gira o painel. Força: `MH3_SYSTEM_SDL=1/0`. Dentro do bloco: `SDL_VIDEODRIVER=sdl2` + `SDL3SHIM_SDL2_VIDEODRIVER=kmsdrm` (o SDL3 do shim NÃO tem kmsdrm próprio: com `kmsdrm` dá "Error initializing SDL: kmsdrm not available"). (O PortRotationFix não serve: ele só trata ports com `run-native.sh`.)
2. **Resolução dinâmica**: antes era `640x480` fixo (e o `mh3menu` regravava 640x480 no `launch.env` a cada abertura). Agora `auto`: altura = lado curto da tela (máx. `MH3_MAX_HEIGHT`, padrão 720), largura 4:3 (ou 16:9 com widescreen). RG52: 960x720 (1280x720 widescreen); R36S continua 640x480. Forçar: `MH3_SURFACE_SIZE=960x720` em `mh3/env.txt`.

Instalação: launcher em `/roms/ports/`, dados em `/roms/ports/mh3/`; `mh3/disc/rom.txt` precisa apontar para o `rom.rvz` real (`/roms/ports/mh3/rom.rvz`, 1ª linha; 2ª linha = tamanho em bytes). `mh3/sin_menu.txt` com `1` pula o menu (que tem os botões do R36S).

3. **Widescreen dinâmico**: antes `MH3_WIDESCREEN=0` fixo (imagem 4:3 com barras pretas nas laterais numa tela 16:9). Agora `auto`: liga em tela 3:2 ou mais larga (RG52: 1280x720 de render). Forçar: `MH3_WIDESCREEN=0` ou `1` em `mh3/env.txt`; ou `widescreen=0/1` em `mh3/menu.cfg`.
4. **Botões**: o db do firmware está no layout Nintendo para o mundo SDL2 e o SDL3 do shim/jogo lê no layout Xbox, então saíam trocados no jogo: A↔B e X↔Y (`MH3_SWAP_AB`), Start↔Select (`MH3_SWAP_START`; o menu do jogo abria no Select) e ombros↔gatilhos (`MH3_SWAP_TRIG`; R/L saíam como RT/LT). O launcher aplica as 3 trocas no mapa do pad detectado (`SDL_GAMECONTROLLERCONFIG`); cada uma desliga com `=0` em `mh3/env.txt`.
5. **Idioma dinâmico**: antes `MH3_LANGUAGE=es` fixo (launcher e `mh3/env.txt` do pacote do grupo; a ROM europeia tem en/fr/de/it/es). Agora: `MH3_LANGUAGE=<código>` em `mh3/env.txt` > `idioma=` do `menu.cfg` > idioma do sistema (se o jogo tiver) > inglês. (Sem português no jogo.)
6. **Select+Start fecha o jogo**: o launcher registra `VAR=MH3` em `/home/ark/.config/KILLIT` e sobe o `killer_daemon.service` do dArkOS (mapa do `rk3562-joystick`: Select=314, Start=315); o `mh3exit` do port continua como segunda via.
7. **Teto de CPU dinâmico**: antes `CPUMAX=1512000` fixo (topo do R36S; o RG52 chega a 2016 MHz). Agora `auto` = não limita (CPU no máximo do aparelho). `CPUMAX=<kHz>` em `mh3/env.txt` fixa um teto; o `mh3menu` grava 1512000 sempre, então esse valor conta como "não escolhido" e qualquer outro valor escolhido no menu é respeitado.

Ainda do R36S: `launch.env`/`pad.cfg` com o GO-Super Gamepad (não copiados). NÃO testado em jogo no RG52 (10/11/2026).


Teste 10/11/2026 (RG52): com o bloco acima o jogo abre, usa GLES 3.2 na Mali-G52, alvo 960x672 e Bruno confirmou que "deu imagem". Pendente: orientação, fluidez, controle. Cuidado em testes: matar o launcher com SIGKILL deixa `/tmp/mh3-nand` montado e `/tmp/mh3-libs` com dono root → na execução seguinte "NANDOpenAsync() failed -8" e tela vazia; sempre `umount /tmp/mh3-nand` antes.

Pendente (10/11): UMA vez o jogo parou sozinho aos 31 s com `MH3 runtime stopped: Native UI draw disagrees with its color pipeline` (status 1), logo depois de Bruno apertar Start+Select (antes do killer_daemon). Em 3 execuções de 50 s sem apertar nada (padrão, 4:3, es) não repetiu. Hipótese: Start abre o menu HOME do Wii (hbm_data.rso) e o desenho dele falha neste caminho de GLES/SDL2. Pedir ao Bruno para apertar só Start e dizer o que aparece.

Cuidado com /tmp: o ES roda o launcher como root e testes por ssh rodam como ark; arquivos de um usuário em /tmp quebram a execução do outro. O launcher agora usa /tmp/mh3-run-$UID.log, mh3-libs-$UID e mh3-nand-$UID, e desmonta um nand.img que tenha sobrado montado.

## Para distribuir
`MH3 RG52 Fix.sh` (gerado de `installer-template.sh` + `Monster Hunter Tri.sh`; v1.0) instala tudo isso no port de outra pessoa: acha o port, confere que o launcher é o original do R36SPORTSBR, guarda `Monster Hunter Tri.sh.orig-rg52fix`, troca o launcher, conserta `mh3/disc/rom.txt` (aponta para o .rvz que achar), tira o `MH3_LANGUAGE=es` fixo do env.txt e limpa sobras de /tmp. `--undo` desfaz. Testado no RG52 do Bruno contra cópia do launcher original (instalar, repetir, desfazer, atualizar, launcher desconhecido, sem port). Não leva arquivos do jogo.
Para regerar após mudar o launcher: substituir `@LAUNCHER@` do template pelo launcher (e `@FIXVER@` pela versão).
