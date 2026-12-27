# The Witcher 2 (Xbox 360 recompilado) - estado

- Atualizado em: 10/12/2026. Etapa 3 concluída até a swapchain Vulkan de 1024×768 no RG43H Pro. Etapa 4 iniciada: pipeline de apresentação com bindings fixos e SPIR-V aceito pelo Mali, ainda sem quadros do jogo.
- Objetivo: Linux ARM64 nativo + Vulkan no RG43H (2 GB). R36S/RG43V fora (1 GB).
- Base: https://github.com/recomp-nx/tw2de_nx commit `0433d6e3` (GPL-3.0; creditar). O upstream usa libnx + deko3d no Switch. A adaptação Linux está no branch local `linux-arm64` do WSL.
- Decisão do usuário (09/12): tentar o port direto, SEM teste sintético antes. Economizar tokens.
- Risco aceito: estimativa não medida de 5-15 fps; RAM real desconhecida (no Switch há ~3 GB).

## Dados necessários (do usuário)
- `default.xex` (Media ID 6FEB834A) + `default.xexp` (title update 1) em `app/assets/`; discos 1 e 2 mesclados.
- Em `<pasta-do-jogo>`:
  xex e xexp COMPLETOS. xex: media 6FEB834A, title 4E4D0855, disco 1/2, sha256 `a7e423f4...`;
  xexp: 2.000.896 bytes, sha256 `815bbe45...` (se é mesmo o TU1 desse xex, a etapa 1 confirma). `Data/` baixado (informado pelo usuário em 09/12; não conferido).
- O código gerado a partir do xex é conteúdo do jogo: não publicar.

## Etapas (uma por sessão)
1. [FEITA 09/12] Gerar o C++ no WSL: SDK com `-DREXGLUE_CODEGEN_ONLY=ON` (aceita Linux) + passos de `build_switch.py`. Exige xex e xexp.
2. Plataforma Linux no SDK: equivalentes de `sdk/src/core/*_switch.cpp` (memória, threads, fiber, exceções), áudio, entrada
   e janela. Procurar primeiro os arquivos POSIX/SDL no ReXGlue original (rexglue/rexglue-sdk). Meta: boot sem vídeo e RAM medida.
3. [FEITA 10/12] Plume Vulkan integrado, dispositivo validado e superfície `VK_KHR_display` e swapchain de 1024×768 criadas no RG43H Pro.
4. Shaders: XenosRecomp para SPIR-V sem bindless (16 texturas + 16 samplers fixos, até 4 conjuntos, evitar dependência de int64 quando possível).
   Ver `port-knowledge/ref/nextos-guia-xbox.md` 7.3 e 7.5. Texturas BC e memexport (`render/draw.cpp`).
5. Imagem, depois som, controle e saves. Só então desempenho (640x360, sombras, terreno = 906 de 1.757 draws).

Parar e reavaliar se, na etapa 2, a RAM sem vídeo já não deixar folga para as texturas.

## Etapa 1 - resultado (09/12)
- WSL `~/witcher2/tw2de_nx` (commit 0433d6e3): `CC=clang CXX=clang++ python3 build_switch.py --codegen-only --batched -j 8` (GCC é recusado).
- xexp confere: patch aplicado, 0.0.0.2 -> 0.0.1.2.
- Saída em `app/generated/default` (532 arquivos, 285 MB; conteúdo do jogo). Log: `~/witcher2/codegen.log`.
- Os passos pós-codegen são os "do Switch" (incluem formas NEON/AArch64); conferir na etapa 2.

## Etapa 2 - teste local (10/12)

- Build existente no WSL em `~/witcher2/tw2de_nx/out/linux/tw2de`, Release, Cortex-A53, sysroot Debian Trixie, backend Plume nulo. SHA-256 `31f800f8e22515f0befeb3c2c7a31bcd9709cc9bfb6cfa2d8c713cb4c2ac286e`. ELF AArch64, GLIBC até 2.38 e GLIBCXX até 3.4.32. As alterações Linux ainda estão na árvore de trabalho do WSL.
- O SDL2 do sysroot de compilação não tinha dependências transitivas completas. `scripts/fetch-linux-runtime.sh` extrai os pacotes ARM64 do Debian Trixie em um diretório separado. `scripts/boot-linux-arm64.sh` executa o jogo com SDL dummy e guarda os logs fora dos dados.
- `Data/` está presente (10 GiB no PC). O boot local montou 161 entradas, aplicou TU1 (0.0.0.2 → 0.0.1.2), iniciou a thread principal em `828812C0` e criou cinco workers de jobs. Foram confirmadas leituras de `names.pool`, `pack0.dzip`, `compiledscripts.w2scripts` e `en0.w2strings`. Log em `~/witcher2/boot-linux.e7R8vV/game.log`.
- O boot seguiu após a falha na abertura de alguns INIs e de `globals/gui`. Traduziu 137 shaders em reNut, abriu o vídeo de abertura `bumpers.usm` e leu os caches de textura, som, animação e shader. O limite de 120 s enviou TERM, com desligamento limpo e saída 124 em `boot.log`. Pico do processo QEMU: 438.348 KiB (428 MiB). RAM nativa, chegada ao menu, imagem, som e controle permanecem sem validação.

## Etapa 2 - teste nativo no RG43H (10/12)

- RG43H Pro de 2 GB, dArkOS 1.13, glibc 2.41, mesmo ELF do teste local (hash acima), SDL dummy para vídeo e áudio. Aplicou TU1, traduziu 137 shaders, leu `bumpers.usm` e chegou a `shader.cache` em cerca de 14 s. Encerrou por TERM aos 120 s com código 124.
- Pico de RSS de 285.148 KiB (278 MiB). Com o EmulationStation aberto, havia ~905 MiB disponíveis antes do teste e ~697 MiB numa amostra durante o boot. O swap usado ficou em 225.720 KiB nas amostras inicial e final.
- O inventário por nome coincidiu com o PC fora de `$SystemUpdate`. Persistem avisos de caminhos de INI e `globals/gui`; o boot continuou depois deles.
- A RAM do boot sem vídeo permite prosseguir para o Vulkan. Uso de memória da GPU, chegada ao menu, imagem, som e controles continuam pendentes. Evidência em [experiments/2026-12-10-rg43h-headless.md](experiments/2026-12-10-rg43h-headless.md).

## Etapa 3 - Vulkan (10/12)

- Candidato original da etapa 3, SHA-256 `2b56080bb9b6f8df3902db49574321f56dfa60b7d71a10c6cf31122f9a00d694`. Referência `out/linux/tw2de` preservada também em `out/linux/tw2de-headless-31f800f8`, com o hash da etapa 2. No console, os dois ELFs estão em `~/witcher2-native/`.
- Boot Vulkan com ES ativo, sem tocar no display: dispositivo Mali-G52, filas, anéis de upload, 192 MiB de heap local reportado pelo VMA antes da swapchain, pico de RSS de 529 MiB. A referência com reNut explícito marcou 327 MiB no backend nulo. Ambos chegaram ao TERM aos 25 s e fecharam normalmente.
- O Mali reportou `descriptorIndexing=false`, `runtimeDescriptorArray=false`, 256 imagens por estágio, `textureCompressionBC=false`, `shaderInt64=true` e `bufferDeviceAddress=true`. O reNut ainda pede 8.192 texturas. A adaptação de descritores também precisa atingir os shaders utilitários de apresentação e resolve antes de medir memória com draws do jogo.
- Teste com o ES parado: plano 0 e swapchain de 1024×768 criados. O backend parou nas tabelas bindless esperadas. Pico de RSS de 648.580 KiB (633 MiB) durante 120 s de boot, com zero draws de GPU. Evidência em [rg43h-vulkan-WylHQq/](experiments/rg43h-vulkan-WylHQq/).

## Etapa 4 - primeiro pipeline com descritores fixos (10/12)

- Candidato WSL `out/linux/tw2de-vulkan`, SHA-256 `407b303cd408dd34b706c8596304a75492e1424e85ab013635cdea6825963d6e`, build ID `9325aa96e8ebca82690554a8e91408d376b12459`, no console como `~/witcher2-native/tw2de-vulkan-407b303c`. A referência `out/linux/tw2de` mantém SHA-256 `31f800f8e22515f0befeb3c2c7a31bcd9709cc9bfb6cfa2d8c713cb4c2ac286e`.
- `glslangValidator` gera os shaders de apresentação para Vulkan 1.2. `spirv-val` aceitou ambos. O fragment shader usa um único conjunto fixo com textura do quadro, sampler e LUT de gama nos bindings 0/1/2. O aparelho criou o pipeline com o mesmo layout. As outras variantes do host, os shaders de jogo e a ligação dos descritores a cada quadro continuam pendentes.
- Próximo passo: em `backend/present.cpp`, ligar textura, sampler e LUT em conjuntos por frame com vida útil até a fence. Em `render/pipeline.cpp::BuildDrawLayout` e `render/draw.cpp`, substituir o bindless dos draws por bindings fixos para os slots usados pelo shader, mantendo texturas 2D, 3D, cubo e stencil com tipos compatíveis. Gerar SPIR-V correspondente no XenosRecomp, avançar em um primeiro quadro e medir RSS e VMA nessa execução. Evidência e roteiro em [experiments/2026-12-10-rg43h-vulkan-display.md](experiments/2026-12-10-rg43h-vulkan-display.md).

## Etapa 4 - descritores de apresentação por frame (10/12)

- Candidato `45bec484` compilado localmente para Linux ARM64. Os dois módulos de apresentação passaram no validador SPIR-V. O código grava textura, sampler e LUT em conjuntos fixos distintos para captura e saída ao painel, com reutilização após a fence do slot.
- A inicialização gráfica ainda para após a alocação dos conjuntos. Faltam o layout fixo dos draws, o SPIR-V dos shaders do jogo, a captura do primeiro quadro e a medição de RAM com renderização. [Build, hashes e próximo corte](experiments/2026-12-10-rg43h-vulkan-present-sets.md).

## Etapa 4 - boot nativo e primeiro pipeline Xenos (10/12)

- No RG43H Pro, esperar 5 s após parar o EmulationStation permitiu que `45bec484` abrisse a swapchain 1024×768 e alocasse os quatro conjuntos de apresentação. O boot de 120 s atingiu 638 MiB de RSS, com zero draws. EmulationStation ativo ao fim, volume 30%.
- Os 137 shaders do cache local passaram no `spirv-val` e os dez pares registrados ligaram. O Mali criou pipeline e conjuntos para VS `19c290f0acdbf138` + PS `bea67aee6795a005` em um verificador com layout de vértices registrado e estado gráfico simplificado.
- A tradução experimental ainda roda fora do reNut. Próximo corte é ligar os buffers e as texturas reais por draw, integrar os resolves e capturar o primeiro quadro. Imagem, áudio, controle, saves e FPS continuam pendentes. [Evidência e scripts](experiments/2026-12-10-rg43h-xenos-spirv.md).

## Etapa 4 - shaders Vulkan de resolve (11/12)

- Build ARM64 `e3ae061f` validado localmente. Quatro variantes de resolve com bindings fixos passaram no `spirv-val` e entraram no execut?vel. A inicializa??o tenta criar os m?dulos de cor e pipelines de profundidade antes da trava de draws.
- O endere?o registrado respondeu ao ping e recusou SSH. Falta validar os pipelines no Mali, ligar os descritores reais de resolves e draws, capturar o primeiro quadro e medir RAM com renderiza??o. [Configura??o e hashes](experiments/2026-12-11-vulkan-fixed-resolves.md).
