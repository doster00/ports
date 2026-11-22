# Donkey Kong Country Returns (Wii, SF8E01) — recompilação estática para RG52 Mini e R36S

Estudo pessoal. O port final **não leva nenhum dado do jogo**: cada pessoa usa a própria imagem do disco.
A pasta `game/` (imagem e disco extraído) nunca entra em zip, repositório ou envio.

## Alvos
| Aparelho | SoC | RAM | GPU | Tela |
|---|---|---|---|---|
| RG52 Mini | RK3562, 4×A53 | 2 GB | Mali-G52 (GLES 3.2, Vulkan 1.3) | 720×1280 vertical (visto 1280×720) |
| R36S | RK3326, 4×A35 | 1 GB | Mali-G31 (GLES 3.2) | 640×480 |

O R36S manda nas decisões: só GLES 3, pouca memória, nada de JIT em tempo de execução.

## Inventário (11/11/2026, `tools/dolinfo.py`)
- `main.dol`: 5,9 MB; código 5,49 MB = 1.374.152 instruções PowerPC; ~15–23 mil funções
  (14.591 prólogos `mflr`, 22.961 `blr`); 90 mil chamadas `bl`. Entrada `0x80006310`.
- Ponto flutuante pesado (41 mil instruções) e *paired singles* do Wii (~9,8 mil: `psq_l/st` + op 4).
- Compilador Metrowerks (ids 4302_145/158); bibliotecas do SDK do Wii no executável:
  OS, GX, VI, AX, AI, DSP, DVD, NAND, SC, SI, EXI, WPAD, KPAD, THP, e o player de vídeo Actimagine (`.mo`).
- 13 módulos `.rso` (1,1 MB) carregados em tempo de execução: código relocável, precisa do mesmo tratamento.
- Disco: 404 arquivos, 3,3 GB. `Worlds/` 2,0 GB em `.pak` (motor da Retro Studios), vídeos 794 MB
  (`.thp` e `.mo`), música 405 MB (`.ras`).

## Passo 1 — mapa do executável (11/11/2026)
`tools/ppcmap.py` (16 s) → `analysis/functions.csv`, `analysis/labels.csv`; `tools/ppccensus.py` → censo.
- **24.794 funções** (14.376 por chamada direta, 7.826 só por ponteiro em dados — vtables/callbacks —,
  2.026 achadas em lacunas, 565 por salto de cauda). Mediana 104 bytes; 90% até 504; maior 8.112.
- Cobertura 96,5%; fora das funções: 142 KB de zeros (alinhamento) e 49 KB não nulos **a examinar**
  (dados dentro do código, p. ex. texto em 0x80004380, e possivelmente funções ainda não alcançadas).
- **180 instruções distintas**; nenhuma desconhecida de verdade (as 3 "desconhecidas" são dados lidos como código).
- Chamadas indiretas: 6.576 `bctrl` (virtuais/callbacks), 569 `bctr` (switches e saltos de cauda), 101 rótulos
  de tabela de switch nos dados. 199 funções "caem" na seguinte (escadas `_savegpr`/`_restgpr`).
- *Paired singles*: 29 tipos, ~9,8 mil usos; quase tudo é carga/gravação quantizada (`psq_l`/`psq_st`),
  que depende dos registradores GQR (o jogo escreve GQR1–7).
- Código de sistema (BAT, SRR0/1, MSR, `rfi`, cache, `sc`) existe só no arranque e no tratamento de
  exceções do SDK: fica **fora** da tradução, substituído pela camada nativa.
- Identificação das funções do SDK: pendente (o decomp-toolkit não foi baixado: binário externo, bloqueado
  pela política de permissões; alternativa: assinaturas próprias a partir das mensagens de erro do SDK).

## Passo 2 — tradutor PPC → C (11/11/2026)
- `tools/ppc2c.py`: traduz o `main.dol` inteiro em 7,5 s → `gen/` (20 arquivos, ~52 MB de C, `funcs.h`, `table.c`).
  Uma função do jogo = `void fn_ADDR(CPU *c)`; desvios internos são `goto`, `bl` é chamada C, `bctr` com tabela
  é `switch`, o resto dos indiretos passa por `ppc_call_indirect` (tabela endereço → função).
- `rt/ppc.h` (CPU, memória big-endian, CR/XER, ponto flutuante, *paired singles*) e `rt/ppc_rt.c`
  (memória de 512 MB reservada, despacho, `psq_l`/`psq_st` com GQR, SPRs, time base).
- Mapa refeito com detecção de tabelas de salto: **22.897 funções**, 179 tabelas (1.863 casos).
- **Compila sem erros** no PC (WSL, gcc -O1, 8 núcleos: 3min45) → `~/dkcr-build/selftest`, 25,6 MB de código.
  `bash tools/build-pc.sh` refaz. O ponto de entrada (0x80006310) executa e fica em laço esperando hardware
  (esperado: a camada do Wii ainda não existe).
- Pendências do tradutor: 378 `bctr` sem tabela reconhecida (chamadas virtuais de cauda ou outro formato de
  switch), 19 tabelas com caso fora da função, 2 saltos para o meio de outra função; 305 instruções não
  traduzidas, todas de sistema (`rfi`, `sc`, registradores de segmento) ou dados lidos como código;
  modo de arredondamento do FPSCR e flag de overflow não são modelados; sem teste de equivalência ainda.

## Passo 3 — camada do Wii (em andamento)
- Compilador cruzado instalado no WSL: `aarch64-linux-gnu-gcc` 15.2 (para o console: `CC=aarch64-linux-gnu-gcc`).
- Rastro de entrada de função: `bash tools/build-pc.sh DEFS=-DPPC_TRACE`; o `selftest <dol> <endereço>` despeja
  as últimas funções depois de 5 s.
- **Primeiro ponto de corte (11/11/2026):** a entrada 0x80006310 executa 198 chamadas e fica em laço em
  `fn_80499ea0`, chamada de dentro da função que contém 0x8049b0b0 (sequência "envia 2 bytes / espera / envia
  4 bytes / espera", com `r3 = 0xCD000000`): transferência EXI (relógio/SRAM) esperando o hardware. Vizinhança
  0x80499xxx–0x8049bxxx = biblioteca EXI do SDK. O port do MH3 substitui as mesmas funções
  (`MH3_EXIInit`, `MH3_EXIProbe`, `MH3_OSInitSram`, `MH3_UnlockSram`).
- **Mecanismo de substituição**: as funções geradas são `weak`; um substituto é a definição forte de `fn_ADDR`
  em `rt/hle_*.c` (`HLE(addr) { ... RET(v); }`, `rt/hle.h`). Acrescentar um não exige regenerar a tradução.
- `tools/fn.py <dol> analysis <addr>...`: função que contém o endereço, chamadores e chamados (com os nomes de
  `analysis/symbols.csv`, onde cada identificação tem grau de confiança e motivo).
- **Ambiente de boot** (`rt/boot.c`): memória baixa como o Wii deixa (id do disco, tamanhos de MEM1/MEM2,
  relógios, versão do IOS) + `fst.bin`/`bi2.bin` no topo da MEM1. Sem isso o arranque esperava para sempre
  (velocidade do barramento zerada).
- Erro meu corrigido: no DOL a faixa de bss cobre `.sdata`/`.sdata2`; zerar o bss **antes** de carregar as seções.
- Paradas vencidas, em ordem: EXI esperando hardware (5 primitivas respondem "feito", `rt/hle_exi.c`) → ponteiro
  nulo (era o erro do bss) → espera de tempo (ambiente de boot) → `sc` do `PPCSync` (vazio) → reset do DSP em
  `__OSInitAudioSystem` (vazio) → `rfi` do modo real em `__OSInitMemoryProtection` e afins (vazios).
- **Parada atual (11/11/2026):** depois de ~680 chamadas a thread principal chama a região 0x804dff…–0x804e2…
  (biblioteca IPC/IOS, a confirmar) e o processador fica no laço ocioso do escalonador (lr 0x804b82dc, ctr
  0x804b7ba0), esperando uma interrupção. Para passar daqui faltam duas peças de desenho:
  1. **Threads e interrupções**: como os `OSThread` do jogo rodam (uma pilha nativa por thread do jogo, troca
     cooperativa nos pontos em que o SDK dorme/acorda threads) e como "interrupções" viram chamadas dos
     tratadores do jogo em pontos seguros (alarmes, retraço de vídeo, respostas do IOS).
  2. **IOS de alto nível**: `IOS_Open/Close/Read/Write/Seek/Ioctl/Ioctlv` respondidos por código nativo
     (`/dev/di` = disco a partir da imagem, `/dev/fs` = saves numa pasta, `/dev/stm`, `/dev/es`, …).
- **IOS nativo, 1ª versão (`rt/ios.c`, 11/11/2026):** as 14 funções `IOS_*` (0x804e07f0–0x804e1720, identificadas
  pela ordem da biblioteca e pelos chamadores) são substituídas; pedidos síncronos respondem na hora, os
  assíncronos enfileiram o callback, entregue quando o jogo religa as interrupções (`OSEnableInterrupts` /
  `OSRestoreInterrupts` substituídas em `rt/hle_os.c`). Com isso a thread não dorme e a parada do escalonador
  sumiu **sem** precisar ainda das threads nativas.
- Dispositivos: `/dev/stm/immediate` e `/dev/stm/eventhook` atendidos. O jogo pede em seguida `/dev/fs`,
  `/dev/net/kd/request` e `/dev/di` (todos ENOENT por enquanto) e fica em laço na biblioteca de DVD (lr 0x804970e0).
- **Próximo:** `/dev/di` — disco virtual montado a partir do disco extraído (`boot.bin`, `bi2.bin`, `apploader.img`,
  `main.dol`, `fst.bin` e os arquivos nos deslocamentos da FST), com os ioctls de leitura de ID, leitura, estado
  da tampa, reset e abertura de partição; depois `/dev/fs` (NAND numa pasta, com `SYSCONF` e `setting.txt`
  gerados) e `/dev/es`. No console, mais tarde, leitor de `.rvz` em C para não exigir o disco extraído.
- `tools/strrefs.py` (strings e quem as usa) e `tools/fnrange.py` (funções de uma faixa com chamadores).

## Marco: o jogo entra na `main` (11/11/2026)
- **`/dev/di` nativo (`rt/di.c`)**: partição montada a partir do disco extraído (`boot.bin`, `bi2.bin`,
  `apploader.img`, `main.dol`, `fst.bin` e os 404 arquivos nos deslocamentos da FST: 409 peças), área bruta do
  disco (`disc/header.bin`, tabela de partições, `disc/region.bin`) e o **modelo de erro de um leitor de varejo**:
  leitura bruta fora da área permitida → erro 0x052100; comando não suportado (p. ex. 0xA4 ReportKey) → 0x052000;
  `0xE0` devolve e limpa o erro. É a verificação padrão do SDK de camada única/dupla (`fn_80497050`); com
  "sucesso" em tudo o jogo ia para a tela de erro fatal (`fn_804b3ab0`).
- **Entrega dos callbacks do IOS**: com interrupções ligadas (MSR.EE) o callback roda logo após o atendimento,
  ainda dentro da chamada assíncrona; com elas desligadas espera até serem religadas.
- Segundo `sc` (`fn_8048fc40`, `sc; blr`) anulado.
- **Resultado**: 144.757 chamadas; pilha na parada (o `selftest` agora a imprime):
  `__start` → `main` (0x80310eb0 +0xe4) → `fn_803af4d0` → `fn_803abf20` → `fn_803ac820` → `fn_804c1d60` →
  `fn_804b8ee0`, onde a thread dorme e o escalonador fica ocioso (lr 0x804b82dc, ctr 0x804b7ba0).
- Ainda "não existe": `/dev/fs` (pedido 3 vezes), `/dev/es`, `/dev/net/kd/request`. O jogo seguiu assim mesmo.

## Threads e interrupções (`rt/threads.c`, 11/11/2026)
- **Threads**: o código de threads do SDK continua traduzido (filas, prioridades, mutex); só o núcleo do
  escalonador, `SelectThread` (0x804b8190), é nativo. Trabalha nas mesmas estruturas do jogo (`RunQueue` em
  0x805cbe90, `RunQueueBits` r13-27056, `RunQueueHint` r13-27060, `Reschedule` r13-27064, thread atual em
  0x800000E4) e troca de **corrotina** (ucontext) onde o console trocaria de contexto: uma por `OSThread`, com
  pilha nativa de 1 MB e `CPU` própria. A thread que cede fica suspensa dentro do `SelectThread` e retorna dele
  ao ser escolhida de novo. Thread nova: registradores vindos do `OSContext` que o `OSCreateThread` preparou.
- **Interrupções**: nada é assíncrono. Nos pontos de interrupção (`OSEnableInterrupts`/`OSRestoreInterrupts`
  religando, a cada 16 chamadas, e o laço ocioso do escalonador) o relógio do host decide o que venceu e os
  **tratadores do próprio jogo** são chamados: retraço de vídeo (tabela 0x80003040, nº 24, a 59,94 Hz, se
  habilitado em 0xCC002030) e decrementador/alarmes (tabela 0x80003000, nº 8; `PPCMtdec` substituída arma o
  prazo). `OSLoadContext` (fim de tratador) volta ao ponto de interrupção por `longjmp`.
- **Validado**: 181 retraços em 3 s; a `main` acorda do `VIWaitForRetrace` e segue.
- **Não exercitado ainda**: criação de thread nova (nenhuma criada até aqui) e alarmes (nenhum armado).
- **Limitação conhecida**: um laço do jogo que espere uma interrupção *sem chamar nada* nunca a recebe. Se
  aparecer, a saída é o tradutor emitir um ponto de interrupção nos laços sem chamadas.

## Parada atual: início do vídeo (GX)
`main` → `fn_803af4d0` → `fn_803abf20` (+0x10c) → `fn_8049eaa4`: escreve um comando no canal do processador
gráfico (0xCC008000) e dorme na fila r13-27392 até a flag r13-27384 mudar — é o "terminou de desenhar"
(`GXDrawDone`). Região 0x8049b…–0x804a0… = biblioteca GX. Não existe GPU do nosso lado.

## Divisão de trabalho a partir daqui
**Rotina (Opus/Sonnet), nesta ordem:**
1. **GPU nula**: substituir `fn_8049eaa4` (e as vizinhas que esperam a GPU) para retornarem na hora, sem desenhar,
   e seguir as paradas seguintes com o ciclo de sempre (rodar → pilha/rastro → `fnsum`/`fn`/`strrefs` →
   substituto em `rt/hle_*.c` → anotar em `symbols.csv` e aqui). Objetivo: o jogo rodar o laço principal "às
   cegas" — isso exercita criação de threads, alarmes, leitura de arquivos do disco, áudio e controles.
2. **`/dev/fs`** (NAND numa pasta; `SYSCONF` e `setting.txt`) e **`/dev/es`** em `rt/ios.c`.
3. **Inventário do GX**: listar as funções da região GX com `fnrange`/`fnsum` e nomeá-las (ordem do SDK:
   GXInit, Fifo, Attr, Misc, Geometry, FrameBuf, Light, Texture, Bump, Tev, Pixel, Draw, Display, Transform…),
   marcando quais o jogo realmente chama e quantas vezes. É a base do desenho do renderizador.
4. **Compilar para ARM64** (`CC=aarch64-linux-gnu-gcc`, BUILD separado) e rodar o `selftest` no RG52 pelo SSH,
   para validar ucontext/longjmp e medir a velocidade do código traduzido no aparelho.
5. **Teste de equivalência do tradutor** (interpretador de referência em Python para funções-folha).

**Desenho (Fable):** o renderizador — em que nível cortar o GX (API de alto nível × fila de comandos),
como mapear TEV/texturas/EFB para GLES 3 pensando no Mali-G31 do R36S, e a apresentação de quadros.
Só vale começar depois dos itens 1 e 3.

## Rodada Sonnet (11/11/2026): GPU nula, laços, WPAD, modelo de registradores
- **GPU nula (`rt/hle_gx.c`)**: `GXDrawDone` (0x8049eaa4) é nativa: faz o flush que o original faz, zera a flag
  (r13-27384), levanta a interrupção "PE finish" e dorme na fila do jogo; o ponto de interrupção entrega o
  **tratador do próprio jogo** (`fn_8049ed88`, achado na tabela de interrupções por endereço), que marca a flag
  e acorda. Caminho fiel, sem pular a espera. Nada é desenhado; as escritas no FIFO (0xCC008000) vão para memória.
- **Cache bloqueado**: `0xE0000000` (16 KB) mapeado (reserva de 512 MB + 64 KB); sem isso, falha de segmentação.
- **Pontos de interrupção em laços** (`PPC_LOOP` no tradutor, orçamento de 16 K voltas): resolve a limitação
  anotada antes (laço sem chamadas nunca via o relógio). Só entrega interrupções se MSR.EE estiver ligado.
- **Controles (`rt/hle_pad.c`, provisório)**: a pilha Bluetooth (HCI → BTE/BTA → WUD → WPAD → KPAD) não tem
  hardware; `fn_804e9f90` (sobe o BTE e espera um evento HCI) é pulada e `WPADGetStatus` (0x804d9aa0) devolve 3
  ("pronto") — o jogo espera exatamente isso em `fn_803873e0` — com nenhum controle conectado.
- **Modelo de registradores (`rt/hw.c`, `hw_tick()`)**: registradores que o jogo espera ver mudar com o tempo,
  atualizados pelo relógio do host nos pontos de interrupção e nas voltas de laço. Primeiro: contador de amostras
  da AI (0xCC006C08/0xCD006C08; roda com AICR bit 0, reinicia com bit 5, 32/48 kHz pelo bit 6).
- **Exercitado e funcionando**: tratador de alarmes do jogo (1.483 alarmes em 5 s), retraço, `GXDrawDone`.
- Ferramentas novas: `tools/fnsum.py` (chamadas + globais de uma função), `PPC_FIRSTCALLS=1` (primeira chamada de
  cada função, em ordem — a sequência de boot), tratador de SIGSEGV no `selftest` (endereço, pilha do host, rastro).
- Build de depuração: `DEFS='-DPPC_TRACE -g'` (o `-g` deixa o executável com 250 MB; o build de console não usa).

## Parada atual (11/11/2026): DSP/AX — decisão de desenho
Pilha: `main` → … → `fn_8046b4f0` → `fn_80488150` → `fn_80489f50` → `fn_80489e60` → `fn_8048ff20`, em laço em
`fn_8048fe00` (lê a caixa de correio do DSP, 0xCC005004) esperando o aperto de mão do DSP. O áudio do Wii é o DSP
rodando o microcódigo "AX" que o jogo carrega; a biblioteca AX conversa com ele por mensagens. Duas saídas:
1. **Emular o protocolo da caixa de correio do AX** (como o "AX HLE" do Dolphin): a biblioteca AX do jogo roda sem
   mudanças e um mixer nativo consome as listas de comandos de voz. Mais fiel; mais código (protocolo + mixer de
   ADPCM/PCM com conversão de taxa, volumes, auxiliares).
2. **Substituir a API AX** (`AXInit`, `AXAcquireVoice`, `AXSetVoice*`, `AXRegisterCallback`…, ~100 funções) por
   versões nativas ligadas a um mixer próprio. Menos protocolo, mas é preciso reproduzir bem o *callback de quadro*
   (a cada 3 ms ou 5 ms) em torno do qual o motor de som do jogo é montado.
**Recomendação para quem retomar (Opus ou Fable)**: tratar primeiro como medição — descobrir quais funções AX o
jogo realmente chama (`PPC_FIRSTCALLS` + `strrefs`) e quantas vozes usa ao mesmo tempo — e só então escolher. Se o
jogo usa só uma parte pequena da API, a opção 2 é mais barata e mais rápida no R36S. Só o aperto de mão
(DSP→CPU = 0x8071FEED) serviria para seguir às cegas por um instante, mas o AX espera logo depois as respostas do
microcódigo; por isso a escolha vem antes.

## Rodada Opus (11/11/2026): DSP nulo, GPU nula completa, mapa v3, zlib — e um erro do tradutor
- **Medição do AX** (`tools/entries.py`): a API AX é usada por 73 entradas, quase todas chamadas por uma camada
  intermediária (0x80467bc0–0x804737a0) e pelos efeitos (AXFX); o tratador do DSP do jogo (`fn_804900e0`) usa o
  protocolo documentado do SDK (0xDCD1000x / 0xCDD1000x / 0xBABE). **Decisão: opção 1** (emular o lado do DSP):
  todas as 170 funções AX/AXFX/DSP continuam traduzidas; só as 4 primitivas da caixa de correio são nativas.
- **DSP nulo, etapa A (`rt/dsp.c`)**: ROM (0x8071FEED + 5 pares 0x80F3xxxx), microcódigo AX "iniciado" (8 KB de
  0x8057bb80, entrada 0x0010), protocolo de quadros (lista de comandos → DSP_YIELD; 0xCDD10000 → DSP_RESUME),
  interrupção do DSP entregue ao tratador do jogo; **interrupção de DMA de áudio** periódica pelo comprimento
  programado em 0xCC005036 (o ritmo dos quadros do AX). As listas de comandos ainda **não são executadas**
  (silêncio, vozes não mudam de estado). **Etapa B** = executar as listas (mixer: PB, ADPCM, SRC, volumes, aux,
  saída por SDL) — ver Dolphin "AXUCode/AXWii" como referência de formato.
- **GPU nula completa**: `GXSetDrawSync` nativa (token no registrador do PE + interrupção "PE token" ao
  tratador do jogo) e **ponto de parada do FIFO do CP** (o jogo marca o fim de cada quadro com
  `GXEnableBreakPt`; a GPU nula o alcança no próximo ponto de interrupção e chama o tratador do CP do jogo,
  `fn_8049c910`). Com isso o ritmo de quadros do jogo funciona: callback do ponto de parada → pré-retraço troca
  o framebuffer → pós-retraço decrementa "quadros em voo" (`fn_803ad6c0/6f0/770`).
- **Mapa v3 (`tools/ppcmap.py`)**: o mapa antigo partia funções grandes (ex.: o `vfprintf` em 0x8047b5dc, cujos
  casos de `switch` via tabela em `.data` viravam "funções"). Agora: inícios fortes (entrada, `bl`, ponteiros em
  dados que parecem início, ponteiros montados no código `lis`+`addi`) delimitam regiões; desvio só é cauda para
  início forte; o resto vira **entrada secundária** (`analysis/entries.csv`, 1.821 em 147 funções), inclusive os
  destinos de saltos de uma função para o meio de outra. Tabelas de `switch` também achadas pelo código que monta
  o endereço delas. Cobertura 97,4% (era 96,5%), código não nulo fora de funções 1,5 KB (eram 49 KB).
- **Tradutor**: funções com entradas extras viram `body_X(c, e)` com um `switch` de entrada e `fn_ADDR`
  pequenas para cada entrada (desvios internos continuam `goto`: laços não aninham chamadas C); `sc` passa a ser
  instrução vazia (a única chamada de sistema do SDK é a de sincronia de cache) — **gen/ regenerado**.
- **zlib nativa (`rt/hle_zlib.c`)**: `fn_80424d60` (um `uncompress`) usa a zlib do host (`-lz`).
- Ferramentas: `tools/entries.py` (API usada de uma região), `tools/whoref.py` (quem referencia um endereço),
  `tools/run-at.sh <s>...` (resumo da parada em vários tempos), `tools/repeat.sh <n> <s>` (reprodutibilidade),
  `SELFTEST_SECS=<s>`.

## ERRO DO TRADUTOR (prioridade, para o Fable)
`ZLIB_COMPARE=1` faz `rt/hle_zlib.c` rodar também o **inflate traduzido do jogo** sobre a mesma entrada e comparar:
- fluxos pequenos (2.378→4.920 e 3.024→7.572 bytes): **idênticos**;
- fluxos grandes (21.347→153.600 e 25.232→153.600): o inflate traduzido devolve **-3 (Z_DATA_ERROR) depois de
  consumir ~139 bytes da entrada e sem escrever nada** — é o trecho do cabeçalho de um bloco Huffman dinâmico e da
  construção das tabelas (`inflate_table`). Mesma entrada → **erro semântico de tradução** (instrução ou despacho de
  `switch`), reproduzível: `ZLIB_COMPARE=1 SELFTEST_SECS=8 ~/dkcr-build/selftest game/disc/DATA/sys/main.dol 80006310`.
- Funções guest: `inflateInit_` 0x80428320, `inflate` 0x804284b0 (6.060 bytes), `inflateEnd` 0x80429c60;
  `inflate_table` e `inflate_fast` estão por perto. Caminho sugerido: teste diferencial por função (rodar só
  `inflate_table` com entradas conhecidas e comparar com a zlib do host), depois por instrução.
- Provável parente: logo depois, uma chamada indireta para **0x9017e784** (endereço de heap usado como ponteiro de
  função, lr 0x80315d94) — pode ser outro sintoma do mesmo erro.
- **Não determinismo**: em ~1 de 6 execuções a inicialização do áudio para cedo (`80489b20`←`80489d50`←`80487e7c`,
  thread dormindo) e uma vez houve falha de segmentação no deslocamento 0x20010000. As interrupções seguem o relógio
  do host; um **modo de relógio virtual** (tempo derivado de contagem de chamadas, também no `mftb`) tornaria as
  execuções reproduzíveis — vale fazer junto com a caça ao erro.

## Próximo (histórico da rodada anterior)
1. **Threads e interrupções** (desenho): descobrir o que `fn_804b8ee0` espera (OSSleepThread/OSWaitCond/alarme?) e
   montar os `OSThread` do jogo em pilhas nativas com troca nos pontos do escalonador do SDK (região
   0x804b7xxx–0x804b8xxx: `fn_804b7ba0` = laço ocioso, `fn_804b8190`, `fn_804b8ee0`), alarmes pelo relógio do host,
   e as "interrupções" (retraço de vídeo, IOS, alarmes) entregues em pontos seguros.
2. `/dev/fs` (NAND numa pasta; `SYSCONF` e `setting.txt` — o Dolphin do RG52 tem cópias geradas por ele em
   `/roms/gc/Wii/shared2/sys` e `/roms/gc/Wii/title/00000001/00000002/data`, úteis para teste) e `/dev/es`.

## Plano
1. **Análise do executável**: limites de função, tabelas de salto, e identificação das funções do SDK por
   assinatura (decomp-toolkit) para saber onde cortar.
2. **Tradutor PPC → C** (um arquivo C por faixa de endereços, registradores numa struct, memória do Wii
   como um bloco de 88 MB em big-endian) + despacho de chamadas indiretas e dos `.rso`.
3. **Camada do Wii no nível do SDK** (como o port do MH3): OS/threads/alarme, DVD lendo da imagem, NAND
   numa pasta, VI, WPAD/KPAD a partir do SDL, AX/DSP para áudio, GX → GLES 3.
4. Ordem de depuração: boot do SDK → `main` do jogo → primeira leitura do disco → primeiro quadro →
   áudio → controle → save → vídeos.
5. Launcher nos moldes do PortMaster, reaproveitando as correções do RG52 feitas para o MH3.

## Ferramentas
- `tools/Dolphin-x64/DolphinTool.exe` (Dolphin 2512 oficial): `extract -i game/dkcr.rvz -o game/disc -q`.
- `tools/dolinfo.py <main.dol>`: resumo do executável.
