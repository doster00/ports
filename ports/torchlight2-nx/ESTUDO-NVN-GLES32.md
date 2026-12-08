# Torchlight II (Switch) → R36S: estudo da camada NVN → GLES 3.2

> **Atualização 07/12/2026 (usuário):** usar o fonte do 20XX como base e pegar tudo o que der; sempre o mais barato,
> sem refazer o que já existe. Zram/swap liberados (o `memory-reserve.sh` do Infernax pode ser usado). Onde este estudo
> diz "não trazer" o zram ou "gerar em vez de reaproveitar", vale esta nota.

> **Atualização 07/12/2026 (fase C):** a seção 3.3 (gerador SASS→GLSL) não foi preciso. Os `.NVN` guardam o fonte GLSL
> original e os includes no bloco `#MSDB`; o catálogo sai do próprio fonte com outro include de plataforma
> (`scripts/nvn_glslc_to_gles.py`, ver STATUS, fase C).

07/12/2026. Começado do zero, sem consultar o port antigo (`ports/torchlight2`) nem a base de `.md`, a pedido do usuário.
Referências externas usadas: o port do Infernax (`Downloads/INFERNAX.zip`, só binário) e o adaptador do 20XX
(`Downloads/20XX (1)/20xx`, com fonte GPL3 em `source/adapter-sources.zip`).

## 1. O que é o jogo (medido)

| Item | Valor |
|---|---|
| Edição | Switch, base `010090400D366000` v0 + update v327680, SDK 8.2.0 |
| Engine | Ogre 1.7.0 com RenderSystem próprio `RenderSystems/Switch` (`OgreSwitchGpuProgram.cpp`), CEGUI |
| Áudio | FMOD (lowlevel) + música OGG solta na RomFS (364 MB) |
| Vídeo | `subsdk0` = `nn::mov` (stagefright/Android). Os MP4 podem ser pulados |
| Código | `main` text 31,4 MB, rodata 5,3 MB, data 0,7 MB, **BSS 116,5 MB**; `sdk` 13 MB; `subsdk0` 6 MB |
| Dados | RomFS 1925 MB: `PAKS/DATA*.PAK` 1,45 GB (DDS/BC dentro), MUSIC 364 MB, MOVIES 182 MB |
| Shaders | **65 programas fechados** em `PROGRAMS/*.NVN`: 56 FixedFunction (VS/PS por permutação), 9 de pós/skinning |
| Disassembly | 56 dos 65 `.NVN` trazem o texto `!!SPA5.3` do GLSLC com atributos e `c[banco][offset]` comentados |
| Opcodes | 44.592 instruções, **28 opcodes distintos** (FFMA FMUL MOV BRA LDC ISETP FADD AST MUFU IPA ALD IMNMX SHL BRX…) |
| Sem disassembly | `POST{BRIGHTPASS,COPY,FXAA,GAUSSIAN,RESOLVE,UPSAMPLEADD}PS`, `POSTVS`, `skin1..4_c` (compute) |
| Permutações | `CONSOLE_SHADERS.PROGRAM` (texto Ogre) lista os `define PERMUTATION_*` de cada variante |

Extração reproduzível: `hactool` com `prod.keys` sem as linhas de tamanho inválido (o `prod.keys` de Downloads tem
uma chave de 34 dígitos que faz o hactool abortar), `--basenca` para o update; `scripts/nso2elfseg.py` descomprime os NSO.
Tudo fica em `gamedata/` (ignorado pelo git, nunca distribuído).

## 2. O que existe pronto lá fora (Infernax / 20XX)

Os dois são o mesmo arcabouço "NextOS" (o binário diz `terminator2d-nextos`; prefixos `T2_`, `COTM_`, `MOMO_`,
`MEGAMAN_`, `AW_`, `ZERO_`, `IX_` = jogos por onde ele passou). Arquitetura:

- **Execução nativa AArch64** dos NSO (Switch e R36S são ARMv8): carregador mapeia `*.seg`, troca `SVC` por desvio a
  stubs (`IX_FAST_SVC` para 0x0b,0x18,0x1a-0x1d), emula leitura de TLS (`tls_stubs.h`), HLE de IPC (`ipc.h`:
  fsp-srv, hid, audren/audout, time, acc, appletOE, set, nifm, bcat, aoc).
- **NVN implementado em cima de GLES 3.2 + EGL + SDL2** (`nvn_render.h` 139 KB, `nvn_textures.h`, `nvn_commands.h`,
  `nvn_queue.h`, `nvn_present.h`, `nvn_memory.h`…). Uma única thread GL com contexto único (`COTM_GL_THREAD`,
  `COTM_SINGLE_CONTEXT`), listas de comando gravadas e reproduzidas na fila.
- **Shader por identidade, não por descompilação**: hash do código + controle → GLSL escrito à mão por jogo
  (`nvn_shader_sources.h`, `ZERO_SHADER_UNRECOGNIZED code-hash=` quando falta). Não há decodificador Maxwell.
- **BC por CPU** (`vendor/bcdec`), ASTC por GL quando há suporte, layout block-linear desfeito na CPU.
- Áudio audren com DSP portado do Ryujinx (MIT), entrada SDL/gptokeyb, saves em pasta.

### O que vale trazer para o nosso port
| Ideia | Origem | Por quê |
|---|---|---|
| Carregador nativo + HLE de IPC + bridge NVN | 20XX (fonte GPL3) | é exatamente a peça que falta; estudar e reaproveitar respeitando a GPL3 (nosso adaptador sai GPL3 com fonte) |
| Render interno 640x360 no RK3326, saída esticada 640x480 | `render-profile.sh` | redução de resolução já validada no mesmo SoC |
| FBO RGB565, `mediump` no fragment, sem `discard`, `glInvalidateFramebuffer`, sem bloom | idem (`XX_*`) | banda de memória do Mali-G31 é o gargalo |
| Cache de shader em disco, cache de uniform/atributo/parâmetro de textura, VBO estável/stream | Infernax (`IX_SHADER_CACHE`, `COTM_*_CACHE`) | corta CPU no único núcleo de GL |
| Teto de GPU 520 MHz só na sessão, restaurado na saída; governadores restaurados (`port_clocks.py`) | 20XX / Infernax | ganho sem overclock nem mudança permanente |
| Lançador: trava de tela (`flock`), `trap` de limpeza, log único, SDL kmsdrm + ALSA, SELECT+START sai, R3 mostra FPS | Infernax | padrão maduro de lançador |
| Pular vídeos (`IX_SKIP_VIDEOS`/`MEGAMAN_OMIT_VIDEOS`) | Infernax/20XX | dispensa `nn::mov`, economiza RAM |
| `NEXTOSSETTINGS` (preserve/stretch, nearest) | ambos | escolha de proporção sem recompilar |

### O que NÃO trazer
- `memory-reserve.sh` do Infernax: cria 1 GiB de zram e força `swappiness=100`. Vai contra a meta (sem swap).
- Distribuir NSP/`prod.keys`/`title.keys` dentro do zip (o 20XX faz isso). Nós entregamos só o adaptador e um preparador.
- GLSL à mão shader por shader sem gerador: aqui são 65 programas e há disassembly. Melhor gerar (seção 3.3).

## 3. Desenho da camada NVN → GLES 3.2

### 3.1 Ponto de entrada
O jogo chama `nvnBootstrapLoader("nvnDeviceGetProcAddress")` e depois pede cada função por nome (539 nomes na rodata).
Devolvemos ponteiros de funções do host. Guest e host usam AAPCS64, então a chamada é direta; o 20XX usa uma ponte
em assembly (`nvn_bridge.S`) só para preservar registradores de plataforma/TLS do guest. Funções não implementadas
devolvem um stub que registra o nome uma vez (lista viva do que o Torchlight usa de verdade).

### 3.2 Objetos e memória
| NVN | GLES 3.2 | Observação |
|---|---|---|
| `MemoryPool` (memória do guest) | nada / buffer de upload | é RAM do guest: textura e buffer vivem ali **e** no GL → dupla residência |
| `Buffer` (endereço GPU num pool) | VBO/IBO/UBO por faixa, `glBufferSubData` quando a faixa suja | rastrear escrita por geração/hash, não por `mprotect` a cada quadro |
| `Texture` + `TextureView` | `glTexStorage2D`; vistas viram cópia ou alias por formato | GLES não tem `glTextureView` |
| block-linear | desfazer na CPU no upload | só no upload |
| BC1/2/3 (DDS do Ogre) | **ETC2/EAC ou ASTC** (Mali-G31 tem os dois em hardware) | ver RAM, seção 4 |
| `Sampler`/`TexturePool`/`SamplerPool` | sampler objects + tabela de handles | handle = `texId \| samplerId<<20` lido do banco de constantes |
| `CommandBuffer` | lista própria gravada na thread do jogo | reproduzida na thread GL na submissão |
| `Queue`/`Sync` | thread GL + `EGL_KHR_fence_sync` | `Sync` do guest só sinaliza após o fence |
| `Window`/`present` | FBO de cena → blit/quad para a superfície EGL | aqui entra a escala (3.4) |
| profundidade [0,1] do NVN | GL usa [-1,1] | no VS: `gl_Position.z = 2z - w` (não há `glClipControl` em GLES) |
| `DrawElementsBaseVertex` | nativo no GLES 3.2 | |

### 3.3 Shaders: gerador SASS→GLSL ES próprio, com "ubershader" para o FixedFunction
1. **Ferramenta offline (Python, PC)** lê o texto `!!SPA` de cada `.NVN`, monta o grafo de blocos (BRA/BRX/SSY) e
   emite GLSL ES 3.10 com registradores como `vec4`/`float` e `c[b][o]` como UBO `std140` (`binding = estágio*16 + b`).
   Só 28 opcodes. Serve para **verificar** o layout dos bancos e como reserva se o passo 2 divergir.
2. **Produção**: os 56 FixedFunction são o FFP do Ogre (luzes, névoa, até 7 estágios de textura, cubemap, matriz de
   textura). Um só GLSL com `#define PERMUTATION_*` (lista exata em `CONSOLE_SHADERS.PROGRAM`) e o layout tirado do
   passo 1 dá código estruturado, `mediump` onde couber e sem o laço `switch(pc)` que o BRX exigiria. Mais rápido no Mali.
3. Os 9 sem disassembly: pós (bloom/FXAA/gauss/resolve) **desligados no R36S** (o 20XX faz o mesmo); `POSTCOPYPS`/`POSTVS`
   triviais à mão; `skin1..4_c` (compute) viram skinning no VS ou na CPU. Precisam de um desmontador Maxwell
   (ex.: o do Ryujinx, MIT) só para confirmar o layout dos buffers.
4. Identidade por SHA-256 do código, como no NextOS; `ZERO_SHADER_UNRECOGNIZED` vira erro com dump.
5. `glProgramBinary` em cache no cartão, para não recompilar a cada abertura.

### 3.4 Redução de resolução
- Forçar modo portátil (`nn::oe` / `appletOE GetOperationMode = Handheld`): o jogo já escolhe 1280x720.
- Interceptar a criação de render targets do tamanho da janela e alocar escalado. R36S: **640x360** (perfil do 20XX
  para RK3326) e opção 480x270. Viewport e scissor escalados na reprodução da lista.
- Apresentação: quad/blit para 640x480 com `stretch` (padrão do 20XX no R36S) ou `preserve` (faixas), via `NEXTOSSETTINGS`.
- RGB565 no FBO de cena, profundidade 16 bits se o jogo não ler profundidade; `glInvalidateFramebuffer` depois do uso.
- Se o Ogre quiser sombras ou RT de profundidade, escalar junto.

## 4. RAM no R36S: meta sem swap

R36S: 1 GB, parte vai para o sistema e a GPU (o Mali usa RAM comum). Meta: **RSS do jogo ≤ 550 MB, swap 0**,
medido por `smaps_rollup` (Pss_Anon, Pss_File) e `/proc/meminfo` durante uma área cheia. Nunca criar zram nem mexer em `swappiness`.

| Fonte de consumo | Plano |
|---|---|
| Texturas BC decodificadas para RGBA8 (8x o BC1) | **Preparador no PC/console**: varre os DDS dos PAK e grava um cache `ETC2/EAC` (ou ASTC 6x6) **a partir do mip 1** (metade da resolução; na tela de 640x480 não se nota). No `TextureCreate`, por hash dos bytes BC, envia o cache em vez de decodificar. RAM de textura cai para ~1/4 do BC original |
| Dupla residência (pool do guest + GL) | depois do upload, `madvise(MADV_DONTNEED)` nas páginas do pool que só têm textura (a CPU do jogo não relê); pool marcado "só GPU" |
| BSS 116 MB e heap do `SetMemoryHeapSize` | mapeamento preguiçoso (página só existe se tocada); medir o heap pedido e limitar; vigiar alocador que zera tudo |
| RomFS | `pread` sob demanda dos arquivos extraídos (vira page cache, que o kernel descarta), não `mmap` de 1,9 GB nem cópia em RAM |
| Vídeos `nn::mov` | não carregar o `subsdk0` de vídeo; `Open` do player devolve "fim" |
| Pós-processo | desligado: sem RT de bloom/gauss (menos RAM e menos GPU) |
| FMOD | música OGG já é stream; conferir o pool fixo do FMOD (pode estar dentro do BSS) |

## 5. Fases e critério de aceite

| Fase | Entrega | Prova |
|---|---|---|
| A | carregador próprio (ou base 20XX) roda `rtld`+`main` até o primeiro `nvnDeviceInitialize` no R36S | log com a lista de funções NVN pedidas |
| B | NVN mínimo: clear + present na tela 640x480 | captura de tela |
| C | gerador SASS→GLSL + ubershader FFP; logo/menu do jogo | captura + `ZERO_SHADER_UNRECOGNIZED` = 0 |
| D | preparador de texturas (ETC2/ASTC, mip 1) + `DONTNEED` nos pools | RSS em menu e em área ≤ 550 MB, swap 0 |
| E | áudio (audren→ALSA), controle, saves; render 640x360 e caches | FPS medido em área; usuário confirma imagem/som/controle |

Riscos: o `DATA.PAK`/`.MAN` principal parece cifrado (só o `DATA2.PAK` mostra zlib cru). O preparador de texturas
pode precisar interceptar em tempo de execução (hash no `TextureCreate`) em vez de abrir o PAK. CPU de 4×A35 a 1,3 GHz
para a lógica do Torchlight é o outro teto, só medível na fase C/E.
