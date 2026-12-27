# CrossCode — estado

- Atualizado: 23/12/2026. Fase: **backend GLES do canvas pronto**; título, mapa e combate abrem no R36S com a imagem conferida
  por captura da janela. Usuário joga pelo menu, salva e confirmou a melhora de fluidez (23/12); som não foi avaliado por ele em separado.
- Proporção: **16:9 (568x320 em 640x360), decisão do usuário** em 18/12. Esticar para 4:3 deixa tudo 33% mais alto.
- Alvo: R36S (RK3326, ~895 MB, Mali-G31, 640x480). Pacote no padrão PortMaster, sem dados do jogo.
- Critério: menu → jogo → save → saída limpa, com fps e RAM medidos no aparelho.

## Jogo (somente leitura)
- `C:/Program Files (x86)/Steam/steamapps/common/CrossCode`, 987 MB; `changelog.json` começa em 1.4.2.
- NW.js; lógica em `assets/js/game.compiled.js` (3,8 MB, Cubic Impact). Só `getContext("2d")`, nenhum WebGL.
- Resolução interna 568x320. Composição vista: source-over, lighter, destination-in/out. Padrões: repeat/x/y.
- Áudio ogg via WebAudio e `new Audio`. Saves por `fs` em `nw.gui App.dataPath`. Gamepad por `navigator.getGamepads`.
- PNG: 543 MB se todos decodificados em RGBA (o jogo não carrega todos juntos; pico não medido). Maior lado: 1600 px.
- `CrossCode.exe` sem seção `.bind`, entrada em `.text` (entropia 6,55): sem SteamStub. Greenworks: uso visto em
  inicialização e conquistas, com falha tratada (`greenworks=null`); nenhuma checagem de licença vista nos trechos lidos.
  Não usar stub que simule Steam.

## Rota escolhida
Node ARM64 do `pmjs_v1.squashfs` (runtime oficial PortMaster, Node 26.12.1, glibc máx. 2.28; fonte
https://github.com/bbbreaddd/pmjs, commit lido 3d08d54, MIT) + camada web dele (DOM, canvas, áudio, saves, controle)
+ bootstrap próprio do CrossCode. O runtime é voltado a RPG Maker MV/MZ: **não roda o CrossCode sem adaptação**.

Canvas do pmjs medido e lento no R36S: trocado pelo backend GLES abaixo.

Descartadas:
- NW.js/Chromium ARM64 + Weston: RAM e CPU de um navegador inteiro em ~895 MB (avaliação, não medido).
- box64 com NW.js x86-64: igual, mais a tradução do JIT.
- Reescrita em C: custo alto demais para 3,8 MB de JS compilado.

## Medições (18/12/2026, 568x320, pmjs com canvas em software)
Tempo de rAF por quadro (média das últimas janelas de 5 s); "sem pixels" = `CC_NULL=native`; "só jogo" = `CC_NULL=context`.

| Cena | Máquina | Completo | Sem pixels | Só jogo | Canvas |
|---|---|---|---|---|---|
| Título | WSL x64 | 29 ms | 1,0 ms | 0,9 ms | 81 drawImage, 9 fillRect/quadro |
| Título | R36S | 80–102 ms (9–10 fps) | 5,5–6,2 ms (59–60 fps) | — | — |
| `autumn.entrance`, parado | WSL x64 | 36 ms | 5,1 ms | 3,7 ms | 106 drawImage/quadro |
| `autumn.entrance`, parado | R36S | 104–116 ms (8–9 fps) | 17–19 ms (40–43 fps) | 16–18 ms (43–45 fps) | 131 drawImage, 4 fillRect/quadro |

- Gargalo: pixels em software (~85% do quadro no mapa). Poucos draws grandes: no R36S, 4 `flip+alpha` = 27,6 ms, 91 comuns = 17,6 ms.
- A lógica (~17 ms, p95 20–24) cabe em 30 fps; **60 fps no mapa não cabe** só com GLES. Combate não medido (deve pesar mais).
- RAM no R36S com o ES parado: MemAvailable caiu de ~720 para 424 MB; sem swap do jogo. Heap V8 45–49 MB. RSS não lido (kernel 4.4).
- Carga até o título: ~26 s no R36S, 6–8 s no WSL. Temperatura até 76,5 °C em sessões curtas.
- Limites: mapa com jogador parado e sem combate; WSL com ruído na 2.ª rodada do mapa (os ms de `calls` de lá não valem).
- Bruto: `experiments/2026-12-18-r36s/`; resumo com `python scripts/summarize.py <pasta>`.

## Backend GLES (18/12/2026)
- `src/native/ccgl.c` (segundo addon, no mesmo contexto GLES do pmjs) + `src/js/gles-canvas.js`. O pmjs não é alterado.
- Ficam na GPU: canvas principal e qualquer canvas que muda enquanto é usado. Imagens e canvas fixos sobem uma vez como textura.
  Um lote por quadro. O que não tem caminho na GPU roda no software do pmjs e o resultado é enviado (contador `gl.slow`;
  0 no mapa e no combate, só a barra de carga usa).
- Coberto: source-over, lighter, source-atop, destination-out/in/over, screen, xor, copy, flip, rotação, escala, alpha, clip retangular.
- `CC_GL=0` volta ao software. `CC_VERIFY=1` desenha cada quadro nos dois caminhos com a mesma entrada e compara (lento).

Imagem contra o software, no R36S, mesmo quadro de `autumn.entrance` (181.760 pixels): diferença média 0,44–0,57 de 255;
14–886 pixels acima de 2 níveis, no máximo 4 acima de 8, nenhum acima de 32. No WSL também em `bergen.bergen`,
`rookie-harbor.center` e `cold-dng.b1.room1`, com combate. Não é idêntica bit a bit: a barrinha de SP, enquanto cresce ou encolhe,
pode ficar com a borda 1 pixel deslocada (arredondamento de escala fracionária).

Tempo no R36S (JS por quadro, média ponderada depois de 2 janelas de 5 s; apresentação à parte, ~4–5 ms):

| Cena | GLES | Software | Só a lógica |
|---|---|---|---|
| `autumn.entrance`, 40 s | **22,1 ms** (janelas 19,6–26,6; p95 26–47), 27–34 fps | 104–116 ms, 8–9 fps | 16–18 ms |
| Combate, 4 ouriços | **34,3 ms** (janelas 29–38; p95 43–62), 15–24 fps | 155 ms, 4–6 fps | 26,5 ms, 25–35 fps |

- Aceite do mapa (<= 25 ms de JS): **cumprido na média, não em todas as janelas** (1 de 8 passou, 26,6). Somando a apresentação, ~26 ms.
- **O combate não chega a 30 fps fixos.** O maior custo agora é a lógica do jogo em JS (~27 ms); o desenho soma ~8 ms.
- Temperatura 74–78 °C, CPU em 1296 MHz. MemAvailable mínimo ~375 MB (software: ~425). Texturas: 26–30 MB.
- **Pendente:** o GLES atrasava a carga em 8 s no R36S (título em ~33,7 s; software ~25,7 s). Corrigido e já copiado para o R36S, mas
  medido só no WSL (sobra 0,6–1 s). As medidas acima são da versão anterior.
- Cena de combate: `CC_COMBAT=4` mantém 4 inimigos na jogadora, que alterna 3 s de golpes e 3 s de arremesso e é curada.
  Compara modos entre si; não é uma luta jogada. Na rodada `clean` do mapa a personagem saiu do ponto inicial (causa não apurada),
  então "parado" não vale para ela.
- Bruto: `experiments/2026-12-18-r36s-gles/`; imagem da janela: `captures/r36s/gles-mapa-e-combate.png`.

## Queda brusca de fps no primeiro chefe (23/12/2026)
- **Confirmado pelo usuário em 23/12/2026, jogando no R36S: "deu certo, melhorou bastante".**
- Queixa do usuário: queda absurda no mapa dos containers = `cargo-ship.boss`. Log dele: 17–21 ms por quadro em 22/12, 47–69 ms no fim de 23/12.
- **Causa 1 (principal), zoom de câmera:** o `fillRect` de tela cheia fica com borda fracionária e `fill()` ia para o software a cada quadro.
  Corrigido em `src/js/gles-canvas.js` (`spans` + `fill`): vai para a GPU com cobertura nas bordas (máx. 1/255 contra o software em 7 modos).
- **Causa 2, clock preso:** CPU máx. 1008 e GPU máx. 400 MHz, contra 1296/520 em `/etc/*-settings.conf`. Restaurado. Quem deixou assim não foi provado.

R36S, 427x320, fps por janela de 4 s, sem as janelas de carga (as com captura de tela ficam mais baixas):

| Cena | Antigo 1008/400 | Novo 1008/400 | Novo 1296/520 |
|---|---|---|---|
| Introdução do chefe, trecho com zoom | 4,5–6 (120–165 ms) | 19–33 (17–24 ms) | 26–41 (14–21 ms) |
| Luta, sem zoom | 27–29 (24–26 ms) | 24–30 (23–29 ms) | 28–35 (20–25 ms) |

- Na luta sem zoom a correção não muda nada; só o clock ajuda. 1296/520 chegou a 77–78 °C em ~75 s; sessão longa não medida.
- Limites: uma rodada por caso, som mudo (`CC_MUTE`), jogadora automática, vitória sobre o chefe não testada.
- Instalado no R36S: `bootstrap.js` md5 21264757…; anterior em `bootstrap.js.bak-20261223-zoom`. Bruto: `experiments/2026-12-23-r36s-boss/`.
- O console tinha mudanças que faltavam aqui (4:3 automático, foco, controle, lançador): sincronizadas em `src/` e
  `patches/pmjs-runtime-focus-pad.patch`. O padrão atual é `ASPECT=auto` (4:3, 427x320 no R36S). **Comparar com o console antes de copiar.**

## O que existe
- `src/js/`: `boot.js` (substitui `node-webkit.html`), `dom.js` (parte do jQuery/DOM), `audio.js` (WebAudio sobre as vozes do
  pmjs; sem compressor nem panorâmica), `gles-canvas.js`, `measure.js`. Arquivos do jogo não são alterados.
- `scripts/build-ccgl.sh` compila o addon no WSL (x64 e ARM64, glibc 2.28) e copia o ARM64 para `build/`.
- `scripts/build-bootstrap.py <pmjs> <saída>` junta os módulos do pmjs com os nossos. Gerar com os módulos do **mesmo** pacote do addon.
- WSL: `~/crosscode` (pmjs 3d08d54 x64 sem Skia65, cópia dos assets); `scripts/wsl-run.sh`, `wsl-measure.sh`.
- R36S: `/roms/ports/crosscode` (runtime oficial 5569021, assets, bootstrap); `scripts/r36s.py`, `r36s-measure.sh` (restaura o ES).
  Lançador `src/CrossCode.sh` instalado em `/roms/ports` (18/12); saves em `crosscode/saves`, log em `crosscode/log.txt`.
  SELECT+START fecha pelo próprio jogo (`boot.js`); testado só no WSL com controle simulado. Ainda não aberto pelo menu.
  `CC_MAP` entra direto num mapa; `CC_MUTE=1` silencia o motor.

## Próximo teste
00. Sessão longa com temperatura no clock normal (1296/520); conferir se o clock volta a ficar preso depois de outro port.
0. Repetir no R36S `title:clean autumn.entrance:long autumn.entrance:long+fight` (carga e tempos finais).
1. Lógica do combate: perfil de CPU do V8 no R36S (`--cpu-prof`) na cena `CC_COMBAT=4`, para achar o que domina os ~27 ms.
   Decidir depois entre otimizar esse ponto e limitar a 30 fps.
2. Usuário abre por `CrossCode.sh` no menu e confirma imagem, som, controle, save e saída com SELECT+START.
3. Pacote: runtime oficial `pmjs_v1.squashfs` em vez da pasta `runtime/`, README, capa, teste de instalação do zero.

## Orientação
Apresenta pelo SDL/KMSDRM do pmjs mais o nosso desenho na janela; nada gira em painel retrato. RG52 não testado.

## Créditos
pmjs: bbbreaddd e colaboradores (MIT, avisos de terceiros no repositório). Port: doster00. IA usada: declarar no post.
