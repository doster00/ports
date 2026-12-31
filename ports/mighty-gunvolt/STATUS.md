# Estado do projeto — Mighty Gunvolt (Switch → R36S)

- Atualizado em: 31/12/2026 (tarde)
- Objetivo e critério: Mighty Gunvolt (Switch, título 01008C001F324000, v0, exibição 2.1.0) jogável no R36S a 30 q/s,
  sem dados do jogo no pacote. A pasta antiga `ports/mightygunvolt` é um port mal feito e foi ignorada a pedido do doster00.
- Rota: NSO originais num runtime Linux ARM64 (linhagem T2/NextOS, GPL3) copiado do Eastward (`src/ew-nx` → `src/mgv-nx`),
  NVN→GLES. Engine "Ice" da Inti Creates. ExeFS: rtld, main, subsdk0 = **glslc**, sdk (sem opengl). Áudio por audout.
- Aparelho: R36S (dArkOSen, Mali-G31 r13p0), testado em 31/12 pelo lançador; `ALPHA-1` instalada em `/roms/ports`.
- Binário: `build/bin/mgv-nx` (zig, aarch64, glibc 2.27), gerado por `scripts/wsl/build.sh`.
- Dados (não distribuir): `gamedata/` (ExeFS/RomFS extraídos com `scripts/wsl/01-extrair.sh`), `build/run/romfs.section`,
  `build/seg`, `build/guest`, `build/shsrc` (GLSL do main), `build/shbin` (assembly NV dos binários).

## Último resultado confirmado
- **ALPHA-1 (31/12/2026, SHA256 `bdd52c34…088a`, publicada como `mightygunvolt-ALPHA-1` com o `-source.zip`):** = test02 + menu, atualização e envio de log.
  R36S: o menu abre e A inicia; título, arquivos, personagens e introdução certos por captura (`captures/alpha1/folha.png`); Select+Start sai, ES volta; saves iguais;
  log enviado pelo menu (Y42N85). O download da atualização pelo menu não foi testado neste port. Teste: `console/menu-teste.sh`. É o jogo original, não o Burst.
- **R36S, 31/12/2026 (`dist/MightyGunvolt-test02.zip`, SHA256 `41171fabd7e203c8d9df42d1464b85a51fdf4f709396e9711efc7b9bb68f4296`):** abre pelo lançador; título, menus, introdução e
  fase TRAIN com inimigos, dano e Game Over, imagem certa por captura (`captures/r36s2/folha.png`). **~58 q/s nos menus, ~55 q/s na fase**
  (3.600 quadros em 66 s), CPU ~40% de um núcleo + 30% na thread do GL, RSS 540→460 MB, 81–83 °C. Saída limpa, ES volta.
  Não verificado: som (testes mudos), botões físicos, save depois de vencer uma fase, imagem no painel vista por alguém.
- **Tela preta do test01 (59 q/s e nada na tela):** causa = `EW_ASYNC=1`, a fila assíncrona do Eastward: o GL lia a memória depois que o
  jogo já a tinha regravado. Só os quadros com leitura forçada por desenho saíam certos. `EW_ASYNC=0` resolve (1.099 de 1.139 quadros
  com imagem). Descartados por teste A/B (`console/ab.sh`): VBO em fluxo, escala 640x360, troca de FBO, barreira com finish, flush por desenho.
- **PC (qemu + llvmpipe, 640x480), com as variáveis do lançador (`scripts/wsl/ql.sh`):** logo, título
  ("PRESS ANY BUTTON", Ver.2.1.0), menu, seleção de arquivo, introdução e **seleção de fase** com imagem certa, 16:9 com
  faixas (`captures/q27/009.png`, `captures/q30/006.png`, `captures/q31/025.png`) e **dentro da fase TRAIN**, andando
  para a direita com a tela rolando (`captures/q34/022.png`, `037.png`). Botões injetados pelo socket de diagnóstico
  funcionam. A introdução só avança com A. Na fase são ~7 desenhos por quadro (leve para o Mali). Save gravado (`mgv_save.bin`, `mgv_sys_save.bin`). Áudio sai (audout 48 kHz).
- Desempenho no qemu não representa o aparelho: ~0,3–0,4 s por quadro no qemu com `ZERO_RENDER_SCALE=4` (antes ~2 s).
- **Pacote `dist/MightyGunvolt-test01.zip`** (SHA256 `ed032260…25b4ea`, + `-source.zip`) montado por `scripts/wsl/pacote.sh test01`: sem dados do jogo
  (conferido), `preparar_dados.py` gera da cópia local segmentos e `romfs.section` idênticos aos do build (`TESTAR=1`).
  Lançador `port/MightyGunvolt.sh` (do Eastward: fecha o ES e volta ao sair, zram por sessão só abaixo de 1,5 GB,
  exitwatch para Select+Start). Sem menu/OTA ainda. Não testado no aparelho.

## Correções feitas (ordem em que apareceram)
1. `ipc.h`: IApplicationFunctions 100–102 (selo de copyright) respondem ok.
2. `nvn_bridge.h`: inteiro do dispositivo 0x54 = 16384 (valor do SDK original).
3. `shaderc/ew_shaderc.cpp`: GLSL com `GL_NV_gpu_shader5` + textura bindless (`uint64_t` no bloco + `sampler2D(h)`)
   reescrito para `uniform sampler2D mgvb_X`, com binding 64+offset/8. `nvn_render.h` (`momo_unit_handle`) lê o handle no UBO.
4. `nvn_shaders.h` + `mgv_binary.h` (novo): 9 programas NVN binários pré-compilados, um estágio cada, reconhecidos pelo SHA do
   controle e trocados por GLSL equivalente escrito a partir do assembly NV (`!!NVvp5.0`/`!!NVfp5.0`) que vem no próprio controle.
5. `ew_glslc.h`: o glslc falso do Eastward não servia à engine do Gunvolt: (a) `compilationStatus` agora é a estrutura completa
   (log, tamanho, **success=1**); (b) tamanho da saída também em **+68** do GLSLCoutput (a engine copia a saída com ele,
   main 0x812f414). Sem isso os 8 shaders compilados em tempo de execução nunca viravam programa, a função de desenho
   (main 0x812df04: só liga o programa se o byte +808 do shader estiver em 1) pulava o BindProgram e a ampliação
   256x240→1920x1080 saía preta. Também: controle reconhecido pelo conteúdo (`EWSH`+SHA), porque a engine copia o controle.

## Hipóteses descartadas
- "Cache de estado do jogo pula o BindProgram": falso. A função de desenho liga o programa sempre que o shader está pronto
  (main 0x812df04–0x812df44); o que faltava era o shader do glslc ficar pronto (q19–q24).
- Descritor de textura regravado no mesmo índice: falso. Só 13 registros, nenhum repetido (q18, `MOMO_DESCRIPTOR_TRACE=1`).

6. `zero_render_scale.h`: cor 1920x1080 RGBA8 flags 8 admitida no modo 4 (alvos grandes em 640x360).
7. `ew_step.h` desligado por padrão (lia/gravava endereços fixos do Eastward a cada Present).
8. `input_host.h`: sem controle (PC), os botões do socket `COTM_INPUT_DIAGNOSTIC` entram e o npad conta como conectado.
9. Despejos `MGV_CONTROL`/`nvn-mgv-*` só com `MGV_SHADER_DUMP=1` (o `asm.sh` precisa dele).

## Próximos passos
1. doster00: conferir no R36S imagem, som, botões, Select+Start e save (Ports → MightyGunvolt; dados já gerados).
2. Opcional: os ~5 q/s que faltam para 60 na fase (a fila assíncrona dava 59, mas sem imagem; teria de copiar a memória no envio).

## Diagnósticos disponíveis (variáveis de ambiente)
`MGV_REC_TRACE=<desenho>` (comandos gravados, com lr), `MGV_PROGRAM_TRACE=1` (Initialize/SetShaders + tabela de importação),
`MGV_HANDLE_SCAN=<índice>`, `MOMO_FBO_FRAME`/`MOMO_PASS_DUMP`, `MOMO_TRACE_FRAME`, `MOMO_DESCRIPTOR_TRACE`.
`MGV_SHADER_DUMP=1` (despejos dos programas binários).
Scripts: `scripts/wsl/q640.sh <tag> <s> [VAR=..]` (rodada rápida 640x480, `LP_NUM_THREADS=8`), `ql.sh` (idem + variáveis do
lançador e 16:9), `qi.sh <tag> <s> "<roteiro>"` (idem + botões por `inj.py`; `SAVE_FROM=<pasta>` parte de um save),
`pacote.sh <versão>`, `dis.sh <ini> <fim>`
(desmonta o main), `disall.sh <regex>`, `ops.sh`/`ops2.sh` (resumo do rastreio).

## Validação
- local/PC: imagem até a seleção de fase (qemu) · aparelho: R36S até a fase TRAIN (capturas) · som: sai no PC, ninguém ouviu ·
  controles: só injetados no PC · saves: gravados no PC.
- Telas (título, `scripts/wsl/telas.sh`, `captures/telas/`): 640x480: PC 31/12; 720x720: PC 31/12; 1024x768: PC 31/12;
  1280x720: PC 31/12; retrato 720x1280: PC 31/12 (gira 90° sozinho, sentido do RG52 herdado do Eastward). Nenhuma em aparelho.
  Acima de 720 pontos o lançador desliga a redução para 640x360 (`ZERO_RENDER_SCALE=0`).

## Como reverter
Tudo fica em `src/mgv-nx` (cópia de `eastward/src/ew-nx`); compare com a original para desfazer.
