# NSMBW no RG43H/R36S com o renderizador vgx — estado em 30/11/2026 (ver 0.15 e 0.18)

Documento de continuidade para o próximo agente (Codex) ou pessoa. Leia a seção 0 inteira antes de
mexer em qualquer coisa. O plano inicial está em `VGX-PLANO.md`; as seções 6 a 9 são o histórico
técnico (o porquê de cada decisão).

## 0. LEIA PRIMEIRO

### 0.1 Estado em uma frase

New Super Mario Bros. Wii (recompilação estática WitherBlitz/WiiCompiled) roda **completo e jogável
no RG43H** com o renderizador **vgx** (GLES, vindo do galaxy-vita) no lugar do aurora/Dawn: imagem
certa, texturas, tiles animados, som, controles, proporção adaptativa, 30 imagens/s (velocidade cheia
com o battery saver) dentro das fases. No **R36S** roda, mas a ~55% da velocidade (CPU fraca).

### 0.2 O que o doster00 (dono) confirmou jogando

- RG43H: nenhum bug visual em título, mapa e fases; som ok; moedas e blocos "?" girando; controles no
  esquema do SNES (pular B/A, correr Y/X, giro no ombro direito, bolha no esquerdo); imagem 4:3 cheia
  ("até mais fluido").
- Não quer o menu Settings do runtime ("não vejo lucro"): ficou escondido (`NSMBW_NO_MENU_PATCH=1`).
- R36S: "lento demais pra um Mario". Decisão dele: **"os dois"** = primeiro pequenos ganhos (feitos,
  rendem pouco, ver 0.5) e depois **otimizar as funções do jogo mais pesadas** (próximo passo, 0.4).

### 0.3 Onde está cada coisa

| o quê | onde |
|---|---|
| árvore de trabalho | WSL (Ubuntu-26.04) `~/nsmbw/base-vgx`: git worktree de `~/nsmbw/base`, ramo `rg43h-vgx`, base `9d8a97f`, **nada commitado** (50 arquivos da passagem mais o candidato NEON) |
| patch da árvore (menos `third_party/` e `runtime/gx_aurora/`) | `vgx-tools/base-vgx-rg43h-vgx.patch` (aplica sobre `9d8a97f`) |
| patch do vgx (contra o galaxy-vita original `81bb9a4`, `~/nsmbw/src/galaxy-vita/platform/vgx/src`) | `vgx-tools/vgx-nsmbw.patch` |
| build | WSL `~/nsmbw/build-a64-vgx/WiiCompiled` (aarch64, ~106 MB; otimização de áudio md5 `bef344ec…`; anterior `WiiCompiled.native-mtx-956aa4e7`) |
| launcher do port (vale para os dois consoles) | `port/New Super Mario Bros. Wii.sh` |
| scripts de build/teste/diagnóstico | `vgx-tools/` (lista na seção 3) |
| fontes traduzidas, uma por função (para ler o que o jogo faz) | WSL `~/nsmbw/srcdump/<ENDERECO>.cpp` (gerado antes da retradução: o corpo das funções é o mesmo, só mudam os registradores que os chamadores passam) |
| versão Dawn (antiga, intacta) | WSL `~/nsmbw/base` (ramo `rg43h`), build `~/nsmbw/build-a64`; no aparelho `nsmbw/WiiCompiled` |

Caminhos relativos a `D:\Projetos\ports\nsmbw-recomp\rg43h\`.

Aparelhos (usuário/senha `ark/ark`, SSH; o SSH demora ~1 min depois de ligar):

| aparelho | IP | sistema | o que tem |
|---|---|---|---|
| RG43H Pro (RK3562, Mali-G52, 1024x768, 2 GB) | $CONSOLE_IP (30/11; antes .x.x) | dArkOS 1.13 (Debian trixie), PAGESIZE 4096 | **30/11: `WiiCompiled.vgx` = `f33d67c1`** (= `8cf9aeeb` do R36S: página fixa + PGO + cópias agrupadas, mais a cronometragem do `RunCopies` em 3 partes e `GXV_COPYRUN=2`/`GXV_CMDDUMP` desligados; build `~/nsmbw/build-a64-pgouse-fpg`), `port.env` novo só com `GXV_COPYRUN=1`, launcher `70281361` (= `port/`). Backups: `WiiCompiled.vgx.db239d91` (27/11) e `../New Super Mario Bros. Wii.sh.2601bf67`. ldd sem falta; **doster00 jogou (30/11 noite): "não vi nenhum problema, rodou muito bem"** (log não lido: SSH caiu; taxa e memória não medidas). Dawn (`WiiCompiled`) intacto |
| R36S (RK3326, Mali-G31, 640x480, 895 MB) | $CONSOLE_IP (Wi-Fi USB; só quando o doster00 liga) | dArkOS trixie, glibc 2.41 | `/roms/ports/nsmbw/` só com a vgx (sem Dawn); **29/11: `WiiCompiled.vgx` = `114ed702` (página fixa + PGO novo, ver 0.13)**; contadores e launcher térmico instalados; `6b67cd5c`, `9084acf0` e `378519ae` em backup; `linux-perf` instalado |

No RG43H também há `linux-perf` e `gdb` instalados por apt. Backups do `Config.toml` do RG43H em
`~/.local/share/WiiCompiled/Config.toml.antes-ab/-snes/-fill`; launcher antigo em
`/roms/ports/nsmbw/launcher-dawn.sh.bak`.

### 0.4 Próximos passos, em ordem

1. **Prioridade do doster00: desempenho no R36S.** Voltar ao RG43H quando o desempenho no R36S estiver
   bom. Otimizar as funções mais pesadas e medir no título e dentro de uma fase. Medida anterior no R36S, thread do jogo no título: 53% código do jogo traduzido (`func_*`), 12%
   vgx, 11% runtime (`InvokeIndirectCpu`, acesso à memória), 6% reverb, 3,5% cola do FIFO. Para
   velocidade cheia no R36S a thread precisa ficar ~1,8x mais rápida (pode não ser alcançável; o
   doster00 sabe). Caminho:
   - perfil com pilha das funções quentes no R36S (`vgx-tools/r36perf.sh` grava 20 s a partir do segundo 55,
     com pilhas e custo inclusivo e próprio, ver 0.6). Quentes já vistas (folha):
     `func_80250E70`, `func_801A2B10`, `func_80079060`, `func_801C0540` (PSMTXConcat), `func_802403C0`,
     `func_80248330`, `func_802821E0`, `func_80078B40`, `func_801A5C10`, `Strcmp_HLE_802e1ab4`.
     Nomes: `projects/nsmbw/MAP.txt` na árvore.
   - reescrever as piores como `PPC_NATIVE_OVERRIDE` em `runtime/src` (ver como o runtime já faz:
     `hle/audio/axfx_reverb_native.cpp`, `hle/nsmbw_camera.cpp`), com a decompilação NSMBW-Decomp
     como referência; funções GX do SDK muito chamadas podem virar os atalhos de `vgx_hle.h`
     (`BeginRaw/RawWrite*`, `LoadXFBE`, `CallList`, `SetArray`).
   - **CUIDADO (bug real que custou horas):** acrescentar ou remover `PPC_NATIVE_OVERRIDE` muda o ABI
     que o tradutor usa nos chamadores. Depois disso é preciso **retraduzir** (`vgx-tools/retr.sh`,
     ~7 min com recompilação), não só regerar shards. Ver 6.1b item 2.
   - medir sempre com o mesmo método: `vgx-tools/r36rates3.sh` (média do título, 100 s, ninguém
     mexendo no console; as rodadas oscilam muito se alguém apertar botões).
2. **Atualizar o RG43H** depois da validação no R36S. Copiar o binário validado para
   `/roms/ports/nsmbw/WiiCompiled.vgx` e o launcher de `port/` para `/roms/ports/` quando ele
   estiver ligado. Conferir md5.
3. **Conferir com o doster00 o HUD em 4:3** (contador de moedas, pontos, tempo nos cantos) dentro de uma
   fase: o Fill encolhe a largura do canvas 2D (832 → 624 unidades) e os cantos podem cortar. Se
   cortar, ajustar a camada 2D para a largura 4:3 em `runtime/src/display_settings.cpp`
   (`ApplyGameCanvas`).
4. **Efeitos ainda não conferidos**: água, partículas, desfoque de profundidade (o aurora tinha
   `depth_blur.cpp`), luz. Fases de castelo/lava/água.
5. Temperatura: com `perfmax` fixo o SoC fica em ~75 °C. Testar sem `perfmax` no RG43H.
6. Menu Settings: **não fazer** (decisão do doster00).
7. Distribuição: o port ainda é só do doster00. Nunca distribuir `nsmbw/game` (disco extraído).

### 0.5 Pequenos ganhos já tentados no R36S (média do título, imagens/s)

padrão 15,4–17,6 · meia resolução (`GXV_RENDER_SIZE=320x264`) 16,1 · sem vsync 15,6 ·
`GXV_SPLIT=1` sem ganho · CPU 1368 MHz (máximo do kernel; o dArkOS deixa 1296) +3% · sem reverb
(`NSMBW_NO_REVERB=1`) ~+3%. Os dois últimos ficaram ligados no launcher para RK3326 (ganho pequeno,
dentro do ruído). Gargalo é CPU (thread do jogo 97%); GPU 10–24%.

### 0.6 Perfil e comparação do R36S (27/11/2026)

Duas rodadas sem entrada por 100 s, com CPU em 1368 MHz e `NSMBW_NO_REVERB=1` no mesmo
`vgxrun.sh`. A média usa apenas a janela estável do título (`STAGE`). Descarta a primeira
amostra da cena e para na transição para o vídeo automático (`MOVIE`). Agora
`r36rates3.sh --log <arquivo>` calcula essa métrica em logs já gravados.

| binário | taxa média | amostras de 5 s |
|---|---:|---|
| referência `378519ae` | 17,26 imagens/s | 17,4 · 17,5 · 17,0 · 17,1 · 17,3 |
| FIFO pré-alocado `b8488c5d` | 17,33 imagens/s | 17,6 · 17,6 · 17,2 · 16,9 |

A diferença ficou dentro da oscilação das amostras. A referência segue instalada e no caminho
principal do build. A experiência está em `vgx-tools/out/r36s-fifo-b8488c5d/` com o patch e o log.
O R36S voltou ao EmulationStation, a 1296 MHz de limite e com os dois canais em 0%. Nesse aparelho
o controle ALSA se chama `Playback`, por isso o `vgxrun.sh` agora tenta esse nome depois de `Master`.

O perfil da referência está em `vgx-tools/out/r36s-baseline-378519ae/`. São 20 s de `cycles:u`
com pilhas, sem perda de amostras. `inclusive-thread.txt` e `self-thread.txt` usam como denominador
a thread do jogo. As porcentagens inclusivas se sobrepõem. `G3dProc` tem 23,23% inclusivo e 0,34%
próprio. Abaixo dele, `nw4r::g3d::CalcWorld` (`80250E70`) tem 11,64% inclusivo e 1,28% próprio.
O custo está dividido entre cálculo de animação, combinação de resultados e matrizes. Nenhuma
função traduzida chegou a 1,5% de custo próprio no título.

### 0.7 Perfil jogando o Mundo 1-1 no R36S

Coleta de 20 s via SSH com o doster00 jogando pelo launcher original, usando o binário `378519ae`.
O launcher começou em 1368 MHz. Durante a coleta, a temperatura do SoC passou de 80,4 °C para
82,7 °C e o teto efetivo da CPU caiu de 1248 para 1008 MHz. O dispositivo `thermal-cpufreq-0`
estava no estado 4 depois da coleta, com a CPU a 1008 MHz. Os pontos passivos do firmware são
70 °C e 85 °C. A taxa observada na janela foi 18,2 · 15,4 · 16,2 · 15,9 imagens/s, com as
amostras seguintes perto de 15–16 imagens/s. A taxa do título e a da fase medem cargas diferentes.

Na fase, `G3dProc` ficou em 18,57% inclusivo, `CalcWorld` em 6,92% e `Audio_HLE_Tick` em 10,46%.
`CalcMixParam` (`802821E0`) foi a função traduzida com mais custo próprio, 2,54%. O relatório e o
log da janela estão em `vgx-tools/out/r36s-world-1-1-378519ae/`.

Antes de atribuir ganhos a novas substituições nativas, repetir a mesma fase a partir de uma
temperatura inicial comparável e registrar frequência e temperatura junto com a taxa. Vale
comparar a taxa sustentada a 1296 MHz (teto normal do firmware antes do jogo) e com o teto de
1368 MHz do launcher, deixando o controle térmico do firmware ativo.

O launcher lê `NSMBW_CPU_LIMIT=firmware` ou `NSMBW_CPU_LIMIT=kernel` de `nsmbw/port.env`.
No RK3326 ele registra `[thermal]` a cada 10 s, com temperatura, frequência atual e teto efetivo.
O modo padrão é `kernel`. A comparação dos dois modos no console ainda está pendente.

O primeiro candidato no código usa NEON nas cargas e escritas de dois floats Gekko no ARM64
(`runtime/include/isa/ppc_isa_quantized.h`). Em AArch64, os testes de PSQ deram 5.058.560 verificações
e o teste diferencial cobriu 300.000 pares com alinhamentos variados. O trecho de leitura passou de
16 para 11 instruções e o de escrita de 22 para 15. O patch está em
`vgx-tools/out/r36s-paired-single-neon.patch`. A versão `9084acf0` foi recompilada e instalada no R36S com o launcher térmico. O microteste no aparelho passou de 38 para 30 ns por par de leitura/escrita. O binário anterior foi preservado como `WiiCompiled.vgx.baseline-378519ae` e o launcher anterior em `nsmbw/launcher-before-neon.sh.bak`.

Rodada com NEON `9084acf0` e teto de 1368 MHz a partir de 62,1 °C. No 1-1 foram 14
amostras de 5 s, com média de 17,24 imagens/s (15,3–19,5), descartando a primeira amostra
da transição. O SoC chegou a 82,7 °C e o teto chegou a 1008 MHz. doster00 ainda percebeu o
jogo lento. O log está em `vgx-tools/out/r36s-neon-9084acf0/kernel.log`. O `port.env` do
R36S está preparado com `NSMBW_CPU_LIMIT=firmware` para a próxima abertura e comparação
com o mesmo binário.

No R36S, o controle interno `GO-Super Gamepad` emite Select/Start como 704/705. O
`port/nsmbw/tools/exitwatch.py` reconhece esse par e está instalado no aparelho. O teste sintético
confirmou a combinação e o código genérico 314/315. A combinação física ainda precisa ser testada.

### 0.8 Diagnóstico de animação e paralelismo no R36S

Com o 1-1 aberto, a amostra de 10 s deu 48,6% de uso total da CPU e 75,5%/64,9% de um
núcleo para as duas threads mais ativas do jogo. Uma amostra mais curta deu 55% do total e
86%/72% nas duas threads, com GPU entre 8% e 26%. O trabalho migra entre núcleos.

O diagnóstico começou com `6b67cd5c`. O R36S está com `NSMBW_POSE_PROBE=1`
e modo de CPU `firmware` no `port.env`. O binário NEON sem diagnóstico está guardado em
`WiiCompiled.vgx.neon-9084acf0`. O log `pose-probe` agrupa 120 passos do jogo por quadro
desenhado ou descartado e por fase do frame. Conta `CalcWorld` e separa `G3dProc` por
operação. Para reproduzir o build, aplicar `vgx-tools/out/pose-probe-runtime.patch` sobre
a árvore NEON se necessário, rodar `pose-probe.py generated/build_shards` e recompilar.
Os hooks ficam em um único shard gerado. Nenhuma assinatura de substituição nativa mudou.

`GXV_SPLIT=1` já permite deslocar preparação de uniformes, registros de desenho e
transformações de vértices para um worker do VGX. A decodificação principal de vértices
continua na thread do jogo. Comparar `GXV_SPLIT=0/1` no 1-1 com o mesmo teto de CPU. A
medição antiga sem ganho foi feita no título.

Na coleta jogada do 1-1 com `GXV_SPLIT=0`, excluindo o primeiro bloco da transição, houve
780 quadros desenhados e 780 descartados. Depois do desenho, `CalcWorld` foi chamado 18.212
vezes nos desenhados e 18.202 nos descartados. Dentro do desenho houve 1.560 chamadas nos
desenhados e zero nos descartados. A etapa depois do desenho integra a atualização do jogo
e precisa de análise de dependências antes de pular qualquer cálculo. Log em
`vgx-tools/out/r36s-pose-6b67cd5c/split-off.log`. Deixado `GXV_SPLIT=1` no `port.env` para
o próximo lançamento, com o mesmo modo de CPU e os mesmos contadores.

No primeiro teste com `GXV_SPLIT=1`, o log confirmou o worker ativo. No 1-1, a média das
oito primeiras amostras completas de 5 s foi 16,64 imagens/s com split e 17,34 sem split.
A rodada com split estava mais quente durante a fase (81,2–83,8 °C, ante 78,8–80,4 °C)
e o percurso foi jogado manualmente. doster00 teve a impressão de ganhar 1–2 quadros, mas
essa comparação ainda não confirmou ganho sustentado. Log em
`vgx-tools/out/r36s-pose-6b67cd5c/split-on.log`.

### 0.9 Candidato nativo de concatenação de matrizes

O patch `vgx-tools/out/r36s-psmtxconcat-native.patch` prepara `PSMTXConcat` (`801C0540`)
como substituição nativa para o produto de duas matrizes afins 3×4. A sequência de
arredondamento de paired singles é preservada e o resultado pode sobrepor uma das entradas.
Comparei os bytes da saída de 80.000 produtos com a tradução atual em AArch64 emulado,
com valores variados, quatro configurações de quantização e destino separado ou sobreposto.
O patch foi aplicado e os chamadores foram retraduzidos. Os contadores foram reinseridos
com `pose-probe.py` antes de compilar. O binário `956aa4e7` foi instalado no R36S e a cópia anterior
está em `WiiCompiled.vgx.pose-6b67cd5c`. Os shards de antes da substituição foram
guardados em `~/nsmbw/generated-vgx-before-native-mtx`. A checagem de dependências
passou no R36S. A rodada em fase ainda está pendente.

### 0.10 Reaproveitamento de conversões de volume

Em `CalcMixParam` (`802821E0`), o gerador emitiu 16 pares de conversões iguais de
`__cvt_fp2unsigned`. Entre as duas chamadas há apenas o teste local contra 65535.
`vgx-tools/optimize-mix-conversion.py generated/build_shards` reconhece o padrão
completo e reaproveita o estado de saída da primeira conversão. A rota original vale
se o alvo base estiver substituído ou se `NSMBW_AUDIO_NO_CONVERSION_REUSE` estiver no
ambiente. `NSMBW_AUDIO_VERIFY_CONVERSION=1` mantém a rota original e compara CR, GPR e
FPR usados pela função. Nenhuma assinatura de substituição nativa mudou.

O candidato `bef344ec` compilou após alterar um único shard. Em um teste com a rotina
original em AArch64 emulado, 87.766 segundas conversões reproduziram o estado da primeira
para entradas que atravessaram a comparação. O candidato foi copiado para
`/roms/ports/nsmbw/WiiCompiled.av` para verificação. O mesmo teste de equivalência passou no Cortex-A35 físico. `bef344ec` está ativo com a cópia de retorno `WiiCompiled.vgx.native-mtx-956aa4e7`. A validação dentro do jogo e a medição de FPS estão pendentes.

### 0.11 PGO (Claude, 27/11 noite): +13% no R36S

`perf stat` no título do R36S com `bef344ec`: IPC 0,25, 33 faltas de L1I por mil instruções e
19 faltas de L2 por mil (~100 milhões de idas à RAM em 20 s). O gargalo é a busca de instruções
(~87 MB de `.text`), não uma função: por isso as substituições nativas rendiam dentro do ruído.

Build com PGO por instrumentação (clang 21):
- `~/nsmbw/pgo/resdir`: resource-dir próprio = headers do clang do host + `libclang_rt.profile-aarch64.a`
  do `libclang-rt-21-dev_21.1.8-6ubuntu1_arm64.deb` (Ubuntu ports).
- `cfgpgo.sh gen|use` (cópia em `vgx-tools/`): mesma configuração do `cfgv.sh`, builds separados
  `~/nsmbw/build-a64-pgogen` e `~/nsmbw/build-a64-pgouse`. Em `use`: `-fprofile-use`,
  `-fsplit-machine-functions -ffunction-sections`. Build total ~30 min cada.
- Gravar o perfil: o jogo não sai de forma limpa (o `timeout` mata) e `__llvm_profile_write_file` é
  oculta no binário. `pgodump.so` (LD_PRELOAD) grava ao receber `SIGUSR1`, com o endereço do símbolo
  em `PGODUMP_ADDR` (`readelf -s`, valor `859aa08` no `cbf5a44e`) somado ao bias do executável.
  `pgorun.sh SEGUNDOS` roda e grava; `touch /tmp/pgo.stop` encerra antes. O binário instrumentado tem
  de ficar em `/roms/ports/nsmbw/` (precisa de `dsp_coef.bin` e `wii_bootstrap` ao lado).
- Perfil atual: doster00 jogando título → mapa → uma fase (~4 min, instrumentado é lento):
  `~/nsmbw/pgo/nsmbw.profdata`.

A/B alternado no título, 100 s, esfriando até < 62 °C (`cmpbin.sh`):

| binário | rodada 1 | rodada 2 | IPC | L1I/mil | L2 refill/mil |
|---|---:|---:|---:|---:|---:|
| `bef344ec` | 16,9 | 17,0 | 0,249 | 33,5 | 19,3 |
| PGO `4f203433` | 19,3 | 19,3 | 0,263 | 25,1 | 19,1 |

Instalado como `/roms/ports/nsmbw/WiiCompiled.vgx` no R36S (backup `WiiCompiled.vgx.bef344ec`;
cópia `WiiCompiled.pgo`). Falta o doster00 jogar uma fase com ele. Próximos passos possíveis: conferir
por que o binário saiu com um único `.text` (o `-Wl,-z,keep-text-section-prefix` não separou
quente/frio), perfil mais longo e com mais fases, e atacar as faltas de L2, que não caíram.

### 0.12 Layout com lld e frameskip maior: sem ganho (27/11 noite)

O primeiro build PGO tinha sido linkado com `ld.bfd` (passar `CMAKE_EXE_LINKER_FLAGS` apaga o
`-fuse-ld=lld` do `_INIT` do toolchain): um `.text` só. Corrigido no `cfgpgo.sh` (`-fuse-ld=lld`); o
binário `a5642aed` tem `.text.hot` 1,4 MB, `.text` 5,4 MB, `.text.unlikely` + `.text.split` 79 MB.
`NSMBW_FRAMESKIP=N` (`display_settings.cpp`, `UndrawnFrame`): N quadros sem desenho entre dois
desenhados com o battery saver (padrão 1 = comportamento antigo). Medido no título (`cmpbin2.sh`):

| binário | imagens/s | passos do jogo/s | IPC | L1I/mil | L2/mil |
|---|---:|---:|---:|---:|---:|
| PGO bfd `4f203433` | 18,65 / 19,20 | ~38 | 0,26 | 25,2 | 19,3 |
| PGO lld `a5642aed` | 18,80 | ~38 | 0,26 | 26,2 | 19,6 |
| PGO lld + `NSMBW_FRAMESKIP=2` | 11,88 | ~36 | 0,29 | 10,9 | 16,2 |

Conclusões: a ordenação de funções não rendeu além do PGO dentro das funções; desenhar menos não
acelera a lógica (o custo do desenho não está no caminho crítico da thread do jogo). O R36S está
limitado pela lógica do jogo em ~38 passos/s (63% de 60). `WiiCompiled.vgx` no R36S = `4f203433`.
Candidato que sobra no caminho da thread do jogo: `Audio_HLE_Tick` (~10% na fase) para outra thread.

### 0.13 Página fixa + PGO novo, áudio, split e battery saver (Claude, 29/11)

Detalhes, tabelas e logs: `vgx-tools/out/r36s-fpg-114ed702/RESULTADO.md`.

**Instalado no R36S:** `WiiCompiled.vgx` = `114ed702` (anterior em `WiiCompiled.vgx.pgo-4f203433`).
`port.env` = `NSMBW_CPU_LIMIT=firmware`, `NSMBW_POSE_PROBE=1`, `GXV_SPLIT=0` (anterior em
`port.env.antes-fpg`). `Config.toml` com `battery_saver = true` (cópia `Config.toml.antes-bsoff`).

1. **Qualidade do código traduzido (item 1 do plano).** O código C++ gerado já mantém GPRs, FPRs e CR em
   variáveis locais e só calcula CR onde um desvio lê. O inchaço sistemático estava no runtime: no AArch64,
   `GuestFlat::RequiresCheckedAccess()` era uma global (`g_requiresCheckedAccess`, tamanho de página do
   kernel) testada em todo `FlatRead*/FlatWrite*`, com o caminho lento `Memory::*` inline por acesso.
   `-DMKW_GUEST_FLAT_FIXED_PAGE_SIZE=1` (via `PGO_EXTRA` em `cfgpgo.sh`) + proteção em
   `GuestFlat::Initialize` (recusa página ≠ 4 KiB): CalcWorld 29,7 → 16,3 KB, binário 115 → 77 MB, código
   ~87 → ~49 MB. PGO refeito (o perfil antigo não casa: o hash do PGO por IR inclui o pré-inlining):
   perfil do título mesclado com o antigo, `~/nsmbw/pgo/fpg-merged.profdata`. Título: 18,84 → 19,36
   imagens/s (+2,8%). Fase 1-1 jogada: 19,04 imagens/s, ~38 passos/s, igual ao antigo.
   **Atenção:** `clang -include cmake_pch.hxx` usa sozinho o `.pch` ao lado; para testar uma flag num
   shard isolado, copie o `.hxx` para outro lugar (senão o `-D` não tem efeito).
2. **Audio_HLE_Tick em outra thread (item 2): inviável sem mudar o som.** ~9 dos 10% são código do jogo
   (`nw4r::snd`, callback do DMA do AI) que depende da exclusão de um núcleo do Gekko; parte nativa ~1,5%.
   A espera da thread do jogo pelo worker de mix (~23 ms/s) é mixagem real no caminho crítico. Espera
   ativa (`NSMBW_MIX_SPIN_US`) testada e descartada. Ficou o diagnóstico `NSMBW_LOG_MIX=1`.
3. **vgx fora da thread do jogo (item 3): não feito.** Medido: `vgx::ProcessStream` = 16,3% da thread do
   jogo no título (CallList 11,9, EmitDraw 4,8, DecodeAttr ~2,7). `GXV_SPLIT=1` e
   `GXV_SPLIT=1 + GXV_SPLIT_COPY=1 + GXV_SPLIT_POLL_US=200` sem ganho (17,68 / 18,07 contra 18,32).
4. **firmware × kernel (item 4): não feito** (só a sessão com `firmware`).
5. **Battery saver desligado:** ~20 imagens/s = ~20 passos/s na 1-1 (metade). Religado.
6. **Thread do jogo dorme ~19%** (81% de CPU no título; render 74%). Trocas de contexto: sono até o retrace
   (`VI_HLE_WaitForNextRetracePoll`), `JoinMix`, `FrontPresent`. O retrace avança pela grade
   (`lastRetrace = retraceStamp`, `AdvanceDueRetraces` entrega até 8 atrasados), então em tese um passo
   atrasado não perde o retrace seguinte inteiro. Falta medir o tempo de cada espera.
7. **NSMBWii-3DS-Recomp (itsinspector, sem licença, só leitura):** no 3DS roda 6–14 imagens/s em cenas
   leves e 1–3 nas pesadas (Azahar). O relatório `docs/3DS_PERFORMANCE_REPORT.md` propõe registradores em
   locais (P3), draws agrupados (P1) e transformação na GPU (P2), coisas que o nosso tradutor e o vgx já
   fazem. O que serve para nós: **P4, o parser do FIFO numa thread GX própria** (no PC deles a thread do
   jogo só escreve num anel; é estável a 60 fps); P9, `fadds/fsubs/fmuls/fdivs` e `ps_add/sub/mul/div` em
   `float` quando as entradas já são de precisão simples (resultado idêntico; madd não); P6, cache para
   chamadas indiretas (conferir `InvokeIndirectCpu`, ~2,6% na fase).

Meta do doster00: ~27 imagens/s (~54 passos/s, +42%) para ser jogável ("o jogo precisa de muita precisão").

**Próximos passos, em ordem:**
1. Medir o tempo (não só as trocas) das esperas da thread do jogo: imprimir `g_retracePollSleepNanos` /
   `g_retracePollSleeps` e o sono do `SleepPreciselyUntil` num logger no estilo do `NSMBW_LOG_MIX`
   (objeto novo, sem mudar função existente, para não invalidar o PGO), e conferir se o passo do jogo está
   quantizado no retrace de 60 Hz.
2. **Thread GX própria (P4 do projeto 3DS):** a cola (`runtime/src/hle/gx_vgx/nsmbw_vgx.cpp`, `Pump`) põe
   os bytes do FIFO num anel e outra thread roda `vgx::ProcessStream`. Pontos de sincronização a respeitar:
   `GX__DrawDone_8016eab0` (nativa), token do PE escrito de volta, status do CP "GP ocioso",
   `DlWrite`/display lists (o jogo já mantém a DL e as texturas válidas até o DrawDone, como no hardware),
   cópias do EFB para a RAM (`patchTex`), `vgx::hle::NotifyGuestWrite`. Medir no título (`cmpbin2.sh`)
   antes de pedir ao doster00 para jogar. Até ~16% da thread do jogo.
3. P9 no tradutor (float onde é exato) e P6 (cache de chamada indireta), cada um com A/B.
4. Item 4 (firmware × kernel) na 1-1 jogada, mesma temperatura inicial.
5. Depois de validar, levar o binário ao RG43H (conferir `getconf PAGESIZE` = 4096 lá antes).

### 0.14 Esperas, thread GX, render e cópias agrupadas (Claude, 29/11 tarde)

Detalhes, patches e logs: `vgx-tools/out/r36s-copyrun-8cf9aeeb/RESULTADO.md`. **Nada novo instalado como
`WiiCompiled.vgx`** (continua `114ed702`). Candidato no R36S: `/roms/ports/nsmbw/WiiCompiled.cr` = `8cf9aeeb`
(logger de esperas + thread GX + cópias agrupadas, todos desligados por padrão). Árvore do WSL com as três
mudanças (originais em `*.antes-waitlog`, `*.antes-gxthread`, `*.antes-copyrun`); build em `build-a64-pgouse-fpg`.

1. **Esperas (`NSMBW_LOG_WAIT=1`, precisa de `NSMBW_LOG_FPS`).** O passo do jogo alterna **exatamente 1 retrace
   (sem desenho) e 2 retraces (com desenho)** = 40 passos/s = 20 imagens/s com o battery saver. O `main` espera o
   retrace a cada passo (~3,5 ms, fila `807602F4`), mas essa espera é preenchida pelo callback de áudio no laço
   ocioso (~110 ms/s), por isso o contador de sono no retrace dá 0. **Com battery saver a taxa estável é 20 ou 30;
   os ~27 da meta são uma mistura.** Ganhos pequenos não aparecem até o par de passos caber em 33 ms (hoje ~43 ms
   de trabalho: falta cortar ~25–35% somando thread do jogo e render).
2. **A thread do jogo espera a thread de render** no `FrameSink` (`GXV_INFLIGHT=2`) 150–220 ms/s: o render também é
   teto (~20 imagens/s). `GXV_INFLIGHT=3` e `GXV_VSYNC=0` sem ganho (antes e depois das cópias agrupadas).
3. **Thread GX própria (`GXV_GXTHREAD=1`, P4 do projeto 3DS): sem ganho, descartada.** Funciona (imagem certa), mas
   o jogo chama `GXDrawDone` 2 vezes por passo e espera nele: a decodificação não se sobrepõe. Com entrega a cada
   4 KB / 1 KB (`GXV_PUMP`) ficou pior (18,65 / 18,12 contra 19,40): a thread GX só passa a esperar o render no lugar
   do jogo. O código fica no patch, desligado.
4. **Perfil da thread de render:** 75% dentro da `libmali`; `CopyTex` 40,6% inclusivo. `GXV_GLSTATS` no título, por
   quadro: 46 cenas (trocas de alvo), 22 no EFB, 24 cópias, 164 draws, 745 KB de vértices. FIFO decodificada
   (`copyparse.py`): **28 cópias 32x32 por quadro = tiles animados** (20 RGBA8 seguidas sem draw entre elas, com
   limpeza; 6 RGB5A3 cada uma após 1 draw; 2 após DLs), cada uma = cópia + blit no atlas + volta ao EFB.
5. **`GXV_COPYRUN=1` (cópias seguidas sem draw: todas as cópias, depois os blits no atlas, depois as limpezas numa
   cena do EFB; só cópias simples de parte do EFB e sem limpeza anterior sobre a origem): +4%** no título,
   19,08 → 19,86 (duas rodadas alternadas; IPC da thread do jogo 0,262 → 0,279). Captura do título certa. **Validado numa fase pelo doster00 (29/11 noite): moedas girando; 20,0 imagens/s
   = 40,0 passos/s estáveis (antes 19,04 / ~38), 76–80 °C, 1296 MHz. INSTALADO:** `WiiCompiled.vgx` = `8cf9aeeb`
   (anterior em `WiiCompiled.vgx.fpg-114ed702`), `port.env` + `GXV_COPYRUN=1 NSMBW_LOG_FPS=1 NSMBW_LOG_WAIT=1`
   (anterior em `port.env.antes-copyrun`). Log: `vgx-tools/out/r36s-copyrun-8cf9aeeb/fase-doster00.log`. Na fase o
   `main` espera ~5 ms por passo (título ~3,5): ainda preso no degrau 1+2 retraces.

**Próximos passos, em ordem:**
1. ~~Validar `GXV_COPYRUN=1` numa fase~~ (feito; falta torná-lo padrão no código do vgx e levar ao RG43H).
2. As 6 cópias que vêm depois de 1 draw cada: desenhar o tile num alvo pequeno próprio (estilo `GXV_PASSHOIST`) para
   não interromper o EFB; juntar os blits no atlas.
3. Medir o tempo de trabalho de cada passo (sem as esperas) com desenho e sem desenho, para saber a distância até
   33 ms por par (o logger hoje mede intervalos, não trabalho).
4. P9 (float no tradutor) e P6 (cache de chamada indireta): exigem retradução + PGO novo; ganho só aparece somado.
5. Vulkan: o blob do R36S expõe Mali-G31 Vulkan 1.0.108 (`vulkaninfo`), mas o vgx só tem backend GLES (>10 mil
   linhas): só considerar depois de esgotar o GLES, e antes com um teste isolado de troca de passe.

### 0.15 Custo das cópias no render, RAM e pausa (Claude, 29/11 noite) — SESSÃO PAUSADA AQUI

**Estado do R36S ao pausar:** `WiiCompiled.vgx` = `8cf9aeeb` (cópias agrupadas), `port.env` com `GXV_COPYRUN=1
NSMBW_LOG_FPS=1 NSMBW_LOG_WAIT=1`, ES ativo, volume 0. Binários de teste no aparelho: `WiiCompiled.cd` (`3b5cc669`,
+ dump), `WiiCompiled.ts` (`dc8f695b`, + `GXV_COPYRUN=2` sem swizzle). **Árvore do WSL à frente do instalado:**
`vgx_backend_gl.cpp` tem também `GXV_CMDDUMP` e `GXV_COPYRUN=2` com swizzle, que **não compila**
(`GL_TEXTURE_SWIZZLE_A` não declarado: definir `0x8E45` ou incluir o cabeçalho GLES3). Os fontes modificados estão
guardados em `vgx-tools/out/r36s-copyrun-8cf9aeeb/fontes-modificados-base-vgx.tgz` (nada commitado no WSL).

**Respondendo "o gargalo é o render?"** É o principal, mas não o único. O render (~50 ms por imagem) segura a taxa em
~20 e a thread do jogo espera por ele 120–270 ms/s. A lógica também está perto: o par de passos tem ~43 ms de
trabalho e precisa caber em 33 para o degrau de 30. `GXV_INFLIGHT=3` reduziu a espera num teste sem mudar a taxa.

1. **As 6 cópias "depois de 1 draw" já eram passes** (`GXV_CMDDUMP=300`, `cmddump-titulo.txt`): o front end desenha
   cada tile direto num alvo 32x32 (`PASS_BEGIN` com `directTex`, parte no atlas de passes 97). Sobram 8 passes
   pequenos, 7 blits no atlas 87 (`patch 87`) e 1 cópia simples do EFB (comando 81). Nada a ganhar ali.
2. **Com `GXV_COPYRUN=1`, no título:** 28 cenas por quadro (antes 47), 5 no EFB (antes 23). **As 20 cópias agrupadas
   ainda custam 13,2–14,0 ms por quadro** (cronometrado dentro de `RunCopies`) = ~0,7 ms por cópia de 32x32 = 43% da
   thread de render. É custo fixo do driver Mali por troca de alvo, não de pixels.
3. **Descartado com medida:** `GXV_POOL_MAX=64` (re-anexação de textura não é o custo; taxa e `fboAttach` iguais);
   páginas grandes para a RAM (faltas de TLB 0,65 + 0,97 por mil instruções, ≤2% dos ciclos; kernel 4.4.189 do R36S
   não tem THP nem hugetlbfs). RAM no jogo: ~290 MB usados, ~550 MB livres. O pré-carregamento do disco
   (`NSMBW_NO_DVD_PRELOAD`) só encurtaria os carregamentos.
4. **`GXV_COPYRUN=2` (glCopyTexSubImage2D) não foi medido de verdade:** as 20 cópias têm a matriz "RGB igual, alpha
   forçado a 1" (linha de alpha 0, soma 1), não identidade; o filtro as recusou (0 cópias pelo caminho novo). A versão
   com swizzle de alpha não compilou (item acima).

5. **Codex (29/11 noite, parou por limite de uso):** medida de referência (19,8, perfil em `out/diag16/`), scripts
   `vgx-tools/diag16-*`, e a correção do build (`0x8E45` no lugar de `GL_TEXTURE_SWIZZLE_A`; original em
   `vgx_backend_gl.cpp.before-diag16`) → binário `29f1dae4` (`WiiCompiled.copy2` no aparelho). Observação dele: o
   runtime já usa tabela hash nas chamadas indiretas (P6 não é cache ausente; medir o custo restante).
6. **`GXV_COPYRUN=2` medido com `29f1dae4` (Claude): DESCARTADO.** As 20 cópias foram pelo `glCopyTexSubImage2D`, e o
   tempo de `RunCopies` subiu: 15,2 / 14,8 ms por quadro contra 13,7 / 13,4 com o quad (imagens/s 19,62 / 19,80
   contra 19,82 / 19,92). ~0,7 ms por cópia com qualquer método. O tempo inclui as 20 limpezas no EFB: separar
   cópias e limpezas é a próxima medida.

7. **Meia resolução (`GXV_RENDER_SIZE=320x264`), retestada porque o render agora é o limite:** título 21,23 contra
   19,80 (um par só; o segundo foi interrompido). **Fase jogada pelo doster00: 22,1 imagens/s = 44,2 passos/s** (46
   amostras; antes 20,0 / 40,0), mas o SoC foi a 81–84 °C e a CPU caiu várias vezes para 1008–1248 MHz.
   **doster00: "a imagem fica bastante serrilhada" → recusada.** Log: `vgx-tools/out/r36s-copyrun-8cf9aeeb/fase-meiares.log`.
   O `autoq` do vgx não serve para isso: o degrau mais baixo é 544x388 e ele só desce com a GPU no limite e a CPU do
   render < 85% (aqui o limite é a CPU no driver). Teste de 544x448 e 480x396 no título começado e interrompido (o
   doster00 encerrou o dia): **pendente**.

**Estado ao parar (29/11 noite):** `WiiCompiled.vgx` = `8cf9aeeb`; `port.env` de volta à resolução cheia
(`GXV_COPYRUN=1 NSMBW_LOG_FPS=1 NSMBW_LOG_WAIT=1`); cópias guardadas: `port.env.antes-copyrun` (sem cópias agrupadas),
`port.env.meiares-320x264`. ES ativo, volume 0. Binários de teste no aparelho: `.wl .gxt .cr .cd .ts .copy2`.

**Próximos passos, em ordem:**
1. Resoluções intermediárias no título (cheia / 544x448 / 480x396 / cheia, com captura) e, se alguma der ganho, o
   doster00 julgar a imagem numa fase. Lembrar da temperatura: menos pixels ainda esquentam o SoC a 81–84 °C.
2. Cronometrar separadamente as três partes de `RunCopies` (cópias, blits no atlas, limpezas).
3. Copiar as 20 de uma vez (uma cópia da faixa 640x32 para uma textura só) e fazer os draws que leem
   tex 20..39 apontarem para a célula certa (estender `AtlasPasses` do front end às cópias simples do EFB).
4. Juntar os 7 blits no atlas 87 num passe só.
5. Depois o lado da lógica: P9 (float no tradutor), P6 (medir o custo restante de `InvokeIndirectCpu`; já há tabela
   hash), com retradução e PGO novo.
6. **Aurora ES2 / GX nativo (hipótese 1 da 0.16, incluída a pedido do doster00 em 30/11):** medir numa fase do R36S a fatia
   da thread do jogo que vai para o GX (funções GX traduzidas + `vgx::ProcessStream`; só o `ProcessStream` já dá 16,3% no
   título). Se for grande, avaliar a Aurora ES2 (`bmdhacks/aurora`, `gles-backend`) ou passar o GX do SDK para nativo.
7. Itens do guia Xbox da NextOS (0.17): frequência da GPU em toda medida e tarefas visuais só nos passos desenhados.

### 0.16 O que o guia da NextOS diz do NSMBW (29/11/2026, leitura apenas, nada testado)

Fonte: "Guia de Ports PS2 GameCube Wii - NextOS" (cópia em `ref/guia-nextos-ps2-gc-wii.html`, texto em
`ref/guia-nextos-ps2-gc-wii.txt`; caps. 6.3, 6.5, 7.6, 7.7, 8.1–8.10). Os números são **deles**, em TV box
Amlogic com Mali-450 e Cortex-A53 (quase sempre a 1,0 GHz por temperatura); não mediram no R36S.

**Referência:** NSMBW deles = WitherBlitz/NSMB-Wii-Multiplayer-Recompilation v0.3.1 (WiiCompiled, GPL-3.0)
sobre **Aurora ES2** (`bmdhacks/aurora`, branch `gles-backend`, MIT; o NextOS só acrescentou 3 commits para
Mali-450), 640 de largura. Lógica 6,1 Hz → ~56–57 Hz (95%), **14–24 imagens/s com 4 passos fixos por imagem**
(2 e 3 opcionais), controle lido a cada passo. Regra deles: velocidade antes de FPS (meta 30 imagens com 2
passos = 100%). Comparação: nosso RG43H já faz 30/30; o R36S faz 40 passos/s (67%) e 20 imagens/s, mas a CPU
dele é A35 (mais fraca que a A53) e o 0.12 mostrou que lá o limite é a lógica (frameskip 2 não acelera).

**Hipóteses para testar, em ordem:**
1. **Quanto da thread do jogo é GX.** No deles o GX do SDK roda nativo (substituições sobre a Aurora); no
   vgx o GX do SDK roda traduzido e o `ProcessStream` decodifica o FIFO na thread do jogo (no RE de GC por AOT
   isso foi ~21% do tempo). Nossos perfis (0.6/0.7) não separam. Medir no R36S, numa fase: inclusivo das funções
   GX traduzidas (faixa de `801c4xxx`/`GX*`) + `vgx::ProcessStream`. Se for grande, avaliar a Aurora ES2 (GLES 2,
   não a Aurora/Dawn que trocamos pelo vgx; nunca testada aqui) ou mover só o GX do SDK para nativo dentro do vgx.
2. **Custo fixo das cópias (~0,7 ms cada, 0.15).** O guia explica: no Mali o custo dominante é trocar de alvo; o
   driver só deixa desenhar num FBO quando a GPU termina o trabalho anterior nele (render e GPU em série). Isso
   bate com "0,7 ms com qualquer método". Técnicas que renderam para eles:
   - rodízio de alvos: 3 por tamanho (Metroid, cópias pequenas, +1,4 fps só com alvo próprio); anel de 3–4 FBOs
     (Metroid 17,7 → 20,2; MH Tri +5%; RE4 66,3 → 60,0 ms). Aqui: não reusar a mesma textura/célula do atlas que a
     GPU ainda está lendo, alternar 2–3 conjuntos de alvos dos tiles entre quadros;
   - cópias pequenas a cada 2 quadros (Metroid +0,7 fps; Star Fox mapas 32x24 a cada 6 quadros 16,4 → 20,8).
     Aqui: atualizar os 20 tiles animados a cada 2 imagens corta ~13,5 → ~7 ms; o doster00 precisa julgar a animação
     das moedas/blocos "?";
   - sonda barata primeiro: pular todas as cópias pequenas (teto; Metroid +3,4 fps) para saber quanto há a ganhar.
   Ressalva: Mali-450 é Utgard; o R36S é Mali-G31 (Bifrost). Medir antes de concluir.
3. **Fim de quadro adiado** (marcador no FIFO, a thread de render fecha o último passe: Metroid 23,35 → 24,7) e
   **esperar só o quadro anterior** (FFCC 12,36 → 13,41): comparar com o nosso `GXV_INFLIGHT`.

**Armadilhas que eles já pagaram no próprio NSMBW (conferir no vgx se mexermos nisso):**
- cache de textura reaproveitado por N quadros sem validar quebra com 3+ passos por imagem; validação por geração
  de escrita falhou com paleta (Mario errado em 6 de 6);
- shader compilado fora da thread dona do contexto → Mario com cores trocadas e castelo branco, aleatório por
  execução, só no aparelho;
- textura indireta com "sem coordenada" codificada como 0 no GLES 2 → Mario/Toads/Goomba escuros (cap. 7.9);
- SDL3 KMSDRM atômico recusa a 1ª troca de buffers: tolerar (eles desistem só após 90 recusas seguidas).

**O que não rendeu para eles (não repetir sem motivo):** fixar threads sem isolar o áudio; prioridade de tempo real;
simulação abaixo de 60 Hz (muda a física); -O3 na lógica inteira; ordenar draws por programa; EFB duplo; FBO por
passe; funções de matriz nativas bit a bit em recomp (Super Paper Mario sem ganho); pular 1 de 4 desenhos.

**Regras de medida deles:** temperatura e frequência em toda medida; falha intermitente só com ≥10 execuções;
ganho de FPS só vale com captura e contagem de erros de shader no log.

### 0.17 O que o guia Xbox da NextOS acrescenta (30/11/2026, leitura apenas, nada testado)

Cópia em `D:/Projetos/claude/port-knowledge/ref/nextos-guia-xbox.md`. As lições gerais foram para a base
(`entries/achar-o-teto-e-medir.md`, `mali-tiler-alvos-copias.md`, `recomp-cadencia-threads.md`). Para o NSMBW:

1. **Teto no G31 = render, como o nosso.** No Black deles (TV box com G31 MP1), o render levava 30 ms e o jogo 18 ms.
   Eles também acham que a ordem de ataque se inverte no G31: primeiro o render, depois a lógica.
2. **Frequência da GPU nunca foi registrada nas nossas medidas.** No G31 deles, o clock ficou preso em 400 MHz ou caiu
   de 800 para 400 com calor, e o FPS caiu pela metade. Acrescentar ao `cmpbin2.sh` a leitura do devfreq da GPU do RK3326
   (caminho a confirmar no aparelho) no início e no fim de cada rodada.
3. **Tarefas visuais só nos passos desenhados** (USF4: 11–14 → 24–26 fps) e **passe de render fora do quadro só de
   lógica** (HP2: 7,4 → 12,5). Conferir o que o NSMBW faz nos passos sem desenho do battery saver. O passo sem desenho
   cabe em 1 retrace, mas qualquer corte nele aproxima o par dos 33 ms.
4. Regra deles de nunca medir abaixo de 640 de largura. O nosso teste de 544/480 é uma escolha de qualidade de imagem
   que o doster00 julga; não é régua de comparação.
5. Fable num R36T (RK3326): o cache de binário de programa não funcionou (22,7 s de shaders a cada abertura). O nosso
   `vgx_shaders.bin` é uma lista de shaders, não um binário do driver; não foi afetado.

### 0.18 Aurora GLES: tamanho da junção (Claude, 30/11/2026, sem aparelho; R36S desligado)

O doster00 pediu para ir direto ao item 6 da 0.15. Nada medido no aparelho nesta sessão.

- **Preparado e não rodado:** `cmpbin2.sh` e `out/r36s-copyrun-8cf9aeeb/cmp3.sh` gravam temperatura, todos os
  `/sys/class/devfreq/*` e as frequências da cpu0/cpu3 antes, aos 8, 55 e 93 s e depois de cada rodada
  (originais `*.antes-freq`). O caminho exato da GPU ainda precisa ser conferido no aparelho. `res4.sh` faz as 4
  resoluções com captura. O binário `f33d67c1` (`out/r36s-tripart/WiiCompiled.tp`) = `29f1dae4` + `RunCopies`
  cronometrado em 3 partes (cópias / blits / limpezas); fonte original em `vgx_backend_gl.cpp.antes-tripart` (WSL).
- **Fonte:** `bmdhacks/aurora`, ramo `gles-backend` = `415ba8d` (MIT, Brian Degenhardt). É **GLES 3** (a NextOS
  fez só um caminho ES 2 para Mali-450 por cima). Começa em "Mali/RG43H port: native vertex fetch, SDL2-shim GLES
  present, render-thread split" e termina em "fix the two GPU-object leaks behind the 1 GB G31 OOM": é mirado em
  portáteis RK3562/G31. Clone em WSL `~/nsmbw/src/aurora-bmd` (remoto `enc` = encounter/aurora).
- **A nossa `aurora-main` não é a Aurora pura:** é o upstream `d10368e` (15/05/2026) + ~17 mil linhas do projeto
  NSMBW (113 arquivos: `sdl_gamepad`, `efb_ram_copy`/`efb_ram_encoder` em WebGPU, `AuroraGxSync`,
  `AuroraAsyncCopies`, `GXApplyBPReg`, agenda de apresentação, MetalFX...). O `gles-backend` parte de `0a5a5d9`
  (07/07, 108 commits depois) + 34 commits GLES (85 arquivos, +8,7 mil/−7,1 mil).
- **Teste 1, a Aurora GLES pura sob o runtime do NSMBW** (WSL `~/nsmbw/base-gles` = cópia de `~/nsmbw/base`, a
  variante Dawn com o GX nativo, com `aurora-main` trocada; a original fica em `aurora-main.nsmbw`; build
  `~/nsmbw/build-a64-gles`, configurado com `vgx-tools/cfgg.sh`): as bibliotecas da Aurora compilam para aarch64,
  mas os 10 objetos do runtime falham por falta das APIs acima (`out/aurora-gles/build-gles-runtime.log`, parcial
  por limite de erros).
- **Teste 2, merge de 3 vias** (base `d10368e`, lado NSMBW, lado gles): **45 arquivos e 254 blocos em conflito**
  (`shader.cpp` 33, `gfx/common.cpp` 32, `gx.cpp` 28, `pipeline_cache.cpp` 19, `command_processor.cpp` 14...),
  mais 11 apagados de um lado e modificados do outro (`webgpu/gpu.cpp`, `rmlui`, Dawn) e o `efb_ram_copy` do NSMBW,
  que é WebGPU e teria de ser reescrito em GL. Lista: `out/aurora-gles/merge-conflitos.txt`. Merge desfeito.
- **Leitura:** é trabalho de vários dias, e o ganho é incerto. Na Aurora, o GX do SDK fica nativo e o
  `ProcessStream` sai da thread do jogo. Isso alivia a lógica. O limite atual, porém, é a thread de render (0.15):
  as cópias de tile pagam o mesmo custo fixo da Mali em qualquer renderizador. A variante `base-gles` também não
  tem nada do trabalho do vgx (PGO, áudio, página fixa, cópias agrupadas). O NSMBW da NextOS sobre a Aurora ES2
  fazia 14–24 imagens/s no Mali-450, desenhando 1 de cada 4 passos.
- **Próximo passo barato, com o aparelho:** medir a fatia do GX na thread do jogo numa fase (`r36perf.sh`, inclusivo
  de `801c4xxx`/GX + `vgx::ProcessStream`). Esse número é o teto do que a Aurora pode render no lado da lógica.

## 1. Como compilar, instalar e testar

**Atenção ao WSL:** `wsl bash -c '...'` passa pelo shell de login, que expande `$VAR` e `$(...)`
antes. Escreva scripts em arquivo e rode `wsl bash arquivo.sh`; para comandos remotos, `rgf.sh` manda
o arquivo por stdin. Heredoc sem aspas também executa crases dentro de comentários (aconteceu).
No Git Bash do Windows, prefixe `MSYS_NO_PATHCONV=1` antes de `wsl ...` com caminhos `/mnt/...`.
Arquivos de texto: editar com ferramentas que preservem UTF-8 (o PowerShell estraga acentos).

1. **Retraduzir** (só quando mudar o conjunto ou a assinatura de `PPC_NATIVE_OVERRIDE`):
   `vgx-tools/retr.sh` (translate-recursive + `shv.sh` + ninja). Só shards: `vgx-tools/shv.sh`.
2. **Configurar** (uma vez; já feito): `vgx-tools/cfgv.sh`.
3. **Compilar**: `cd ~/nsmbw/build-a64-vgx && nice -n 10 ninja -j8 WiiCompiled` (~40 s se só mudou
   runtime/cola/vgx; recompilação total ~25–30 min).
4. **Instalar**: `scp WiiCompiled ark@IP:/roms/ports/nsmbw/WiiCompiled.vgx` e o launcher para
   `/roms/ports/`. Conferir md5.
5. **Testar** (toma a tela do console: **combinar com o doster00 antes**): copiar `vgx-tools/vgxrun.sh`
   para `/tmp/vgxrun.sh` e rodar `/tmp/vgxrun.sh SEGUNDOS [VAR=valor ...]`. Ele para o ES, carrega os
   controles do PortMaster, roda o binário, grava `/tmp/vgxrun.log`, volta o ES e **zera o volume**
   (regra do doster00). Ou pedir ao doster00 para abrir pelo menu Ports (launcher real; log em
   `/roms/ports/nsmbw/log.txt`).

## 2. Arquitetura

O vgx é um "GPU do Wii": consome o fluxo bruto do FIFO (BP/CP/XF/primitivas) com
`vgx::ProcessStream`. O tradutor do runtime já troca toda escrita no gather pipe por
`GX_HLE_FIFO_Write8/16/32/Float/Burst`. Então:

1. Na variante vgx **não há substituições GX**: as 142 `PPC_NATIVE_OVERRIDE` de `runtime/src/hle/gx`
   foram movidas para `runtime/gx_aurora/` (fora do alcance do tradutor). Roda o GX original do SDK,
   traduzido.
2. Os bytes do gather pipe vão para um buffer e daí para o `ProcessStream` (thread do jogo); cada
   quadro pronto vai para a thread de render (contexto GLES 3 do SDL3 no KMSDRM, criado na thread
   principal e ativado na de render: criar direto na de render dá `EGL_BAD_ACCESS`), que apresenta a
   cada cópia para a tela.
3. As páginas de registradores CP `0xCC000000`, PE `0xCC001000`, PI `0xCC003000` viram memória
   (`GuestFlat::BackRegisterPage`); o token do PE é escrito de volta; o status do CP diz "GP ocioso".
4. Display lists: quando a base do FIFO da CPU (PI `0x0C`) difere da do GP (CP `0x20/22`), os bytes
   vão para a RAM no ponteiro do PI (`DlWrite`), como no hardware.
5. O aurora continua só para janela, entrada e áudio (`AURORA_ENABLE_GX=OFF`).
6. vgx copiado para `third_party/vgx` (Unlicense, `ORIGEM.txt`: galaxy-vita `81bb9a4`). **Não** usar
   código de `CBOC-Vita-Lab/strikers-charged-vita` (sem licença) nem de
   `itsinspector/NSMBWii-3DS-Recomp` (sem licença; mesma arquitetura de FIFO bruto, só leitura).

Substituições nativas da variante (em `nsmbw_vgx.cpp`): `801c4ea0` `GX__DrawDone_8016eab0` (nome
obrigatório, `native_cpu_calls.inc` chama por ele), `801c4ce0` GXAbortFrame (nada), `801c4b30`
GXResetWriteGatherPipe (nada).

Padrões da cola (`runtime/src/hle/gx_vgx/nsmbw_vgx.cpp`): `GXV_EFB_HEIGHT=528`, `GXV_INFLIGHT=2`,
`GXV_VSYNC=1`, lista de shaders em `~/.local/share/WiiCompiled/vgx_shaders.bin`
(`GXV_SHADERLIST=caminho|none`), `GXV_PUMP=65536`. No vgx: `GXV_ARRAYS_LE=0`, `GXV_PATCH=1`.

## 3. Ferramentas (`vgx-tools/`)

| arquivo | para quê |
|---|---|
| `retr.sh`, `shv.sh`, `cfgv.sh` | retraduzir / regerar shards / configurar o cmake |
| `vgxrun.sh` | rodar no aparelho (ver 1.5) |
| `vgxtest.sh`, `bs.sh`, `rates.sh` | copiar+rodar+baixar log e captura; sequência de capturas com battery saver dado; comparar configs pelo `rate:` |
| `r36run.sh`, `r36rates*.sh`, `r36perf.sh`, `r36perf2.sh`, `perfrun.sh`, `hw.sh` | medições (R36S/RG43H): taxa média, perfil por categoria, CPU/GPU/memória/temperatura |
| `gdbwatch.sh` | gdb com watchpoint de hardware em memória do convidado (base `0x40_0000_0000`) |
| `mos.py`, `ppm2png.py`, `gxparse.py`, `srcdump.py`, `cmpd.py` | mosaico de capturas, PPM→PNG, decodificar dump do FIFO, gerar srcdump, comparar traces |
| `patch_atlas.py` | o script que aplicou o remendo de tiles animados (referência) |
| `rg.sh`, `rgf.sh` | comando / arquivo remoto no RG43H |
| `cfgpgo.sh` (`PGO_SUFFIX`, `PGO_PROFILE`, `PGO_EXTRA`), `pgorun.sh`, `cmpbin2.sh` | PGO e A/B no título (R36S: copiar para `/tmp`, que some no reboot, junto com `vgxrunb.sh` e `r36rates3.sh`) |
| `r36thr.sh`, `r36switch.sh`, `r36perfb.sh`, `cmpmix.sh` | CPU por thread; onde a thread do jogo dorme (perf `context-switches`); perfil de ciclos de qualquer binário; A/B com médias do `NSMBW_LOG_MIX` (29/11) |

Variáveis de diagnóstico: `GXV_SHOT=N`, `GXV_SHOTSEQ=primeiro,quantos[,minprims]`,
`GXV_FIFODUMP=1` (+`GXV_FIFODUMP_SKIP`), `GXV_TEXLOG=N`, `GXV_PATCHLOG=1`, `GXV_COPYLOG=a-b`,
`GXV_TRACESEQ=minprims,de,até` (usa o `GXV_TRACE` do vgx), `GXV_SHOW_EMPTY=1`, `GXV_TRACK=0`, e as do
vgx (`GXV_STATS`, `GXV_TEXDUMP`, `GXV_SPLIT`...). Capturas do EFB saem de cabeça para baixo.
O log tem `[vgx] rate:` (imagens/s a cada 5 s), `copy N:`, `present N`, `display:` (aspecto).

## 4. O que foi mudado (resumo)

Árvore `base-vgx` (detalhes no patch):
- build: opção `NSMBW_VGX` (CMakeLists), biblioteca `nsmbw_vgx`, `NSMBW_GX_LINK`; aurora sem GX com
  janela GLES 3 e ImGui compilável; `main.cpp` não exige Vulkan sem GX; várias páginas de registrador
  "backed" (`guest_flat_memory`).
- cola `hle/gx_vgx/nsmbw_vgx.cpp` (FIFO→vgx, display lists, apresentação, logs) e
  `aurora_gx_stubs.cpp` (funções do aurora sem GX; `AuroraSetWidePerspectiveAspect` → vgx).
- `settings_overlay.cpp`: sem ImGui, `Draw()` ainda faz `WiiRemoteInput::Poll`,
  `ApplyConfiguredMappings` (sem isso o `[controller]` do Config.toml nunca valia) e
  `PersistDisplayModeIfChanged`; `SetTopBarVisible` não abre sem ImGui (menu invisível prendia os
  controles).
- `display_settings.cpp`: Fill também para telas mais estreitas que 16:9 (`SurfaceNot169`).
- `hle/audio/axfx_reverb_native.cpp`: `NSMBW_NO_REVERB=1` zera os buffers aux (sem eco).
- `generated/` retraduzido sem as substituições GX (backup do antigo em
  `~/nsmbw/generated-vgx-antes-retraducao`).

vgx (`vgx-nsmbw.patch`): arrays big-endian (`GXV_ARRAYS_LE`); `ReadProj`/`SetProjFitAspect`
(projeções "de tela" 16:9 reajustadas para a proporção da tela, como o aurora fazia); tiles animados
(`CopyTexCmd::patchTex`, `FindPatchTarget`, `PatchCopyInto` com `glBlitFramebuffer`); logs
`GXV_TEXLOG`/`GXV_PATCHLOG`; `TraceFrameAt`.

Launcher (`port/New Super Mario Bros. Wii.sh`): `NSMBW_RENDERER` (vgx padrão; `dawn` no `port.env`),
tamanho do painel por `/sys/class/drm`, cria o `Config.toml` na primeira vez (disco, battery saver,
`aspect_mode = 2`, botões), corrige `dvd_root`, `NSMBW_NO_MENU_PATCH=1` na vgx, controles do
PortMaster, e no RK3326 `NSMBW_NO_REVERB=1` + CPU no máximo do kernel (restaura ao sair).

Fora das árvores: `~/nsmbw/sysroot-trixie-arm64/include -> usr/include` (sem esse link o ninja
recompilava tudo a cada build).

## 5. Controles (referência)

O runtime usa o pad como Wii Remote deitado: `[controller]` `a` → botão 2 (pular), `b`/`x` → 1
(correr/pegar/fogo), `y` → A (bolha), `z` → sacudir (giro), `start` → +. Os valores são posições
físicas do SDL (`south` = de baixo, `east` = direita...), que no RG43H batem com as letras impressas
(códigos 304/305/307/308 do `es_input.cfg`). Até dois botões por ação (`"south,east"`).

## 6. Histórico: problemas resolvidos (por que as coisas são como são)

### 6.1 Primeira imagem (27/11 manhã)

- Recompilação total a cada build → link `include` no sysroot.
- aurora exigia Vulkan → verificação só com GX.
- Página de registradores ligada tarde demais → no início do runtime.
- Custo quadrático com primitivas grandes byte a byte → nova tentativa só a cada +64 KiB (`sNextPump`).
- MEM2 registrada com 64 MiB → 128 MiB.
- Tela piscando: o jogo faz duas cópias para a tela por quadro, a segunda de um EFB vazio (é como
  ele limpa); a cópia de quadro sem primitivas não é apresentada (`sCopyEmpty`).

### 6.1b Texturas cinzas, fundo preto, geometria gigante (27/11 tarde)

1. **Display lists** gravadas na RAM pela cola (`DlWrite`), como no hardware.
2. **Bug de ABI da tradução (causa do cinza):** `func_801C74C0` (GXLoadTexObj) não gravava
   `ctx->gpr[5]` antes de chamar `func_801C7350` (GXLoadTexObjPreLoaded): a tradução base tinha sido
   feita com as substituições do aurora presentes e o tradutor usa a assinatura da substituição.
   Resolvido retraduzindo (`retr.sh`). Achado com gdb (breakpoint condicional em
   `GX_HLE_FIFO_Write32` e watchpoint nas tabelas de id em `0x804295C0`; r13 = `0x8042F680`).
3. **EFB de 528 linhas:** o jogo desenha abaixo da área visível (linhas 456–528) e copia blocos de
   lá para texturas do cenário.
4. **Arrays big-endian:** o vgx marcava arrays como little-endian (certo no Galaxy nativo, errado
   aqui). Assinatura do erro: `4.6006e-41` = `1.0f` com bytes trocados.
5. Sem efeito (descartados): battery_saver, `GXV_REGSHADOW=0`, `GXV_TRACK=0`, `GXV_PUMP=1024`.

### 6.2 Tarde/noite (teste do doster00)

- Travadinhas ao iniciar = compilação de shader → lista de shaders ligada.
- Velocidade no RG43H: thread do jogo esperava a de render ~40% → `GXV_INFLIGHT=2` (título 24→28,
  fases 30/30).
- Controles e menu Settings (ver 4).
- Proporção adaptativa (Fill estendido + `ReadProj`).
- Moedas/blocos "?" parados: o jogo copia os quadros da animação (RGB5A3 32x32) para dentro do atlas
  de tiles 1024x1024; o vgx só reconhecia cópias no início de uma textura → remendo no atlas.
- Consumo no RG43H (título, perfmax): RSS 415 MB; CPU ~49% de 4 núcleos (jogo 80%, render 64%, Mali
  26%); GPU ~22%; SoC 75 °C.
- R36S: ver 0.5.

## 7. Fora desta frente

- dArkOS 1.13 para o RG43H publicado (memória `rg43h-1.13`).
- Berserk Boy (GOG, GameMaker): **parado** a pedido do doster00. É YYC (o `data.win` não tem
  `CODE/VARI/FUNC`), então gmloader-next não serve; gm-recomp (x86→WebAssembly no navegador) e
  kwik-yyc (só builds Linux, prova de conceito) também não. Extração em WSL
  `~/ports-work/berserkboy/extract` (1,2 GB). Caminho futuro possível para outros jogos: YYC **com
  versão Linux** via box64.
