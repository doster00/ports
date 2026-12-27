# Etapa 4 — apresentação e primeiro pipeline Xenos no Mali

10/12/2026. RG43H Pro de 2 GB, dArkOS 1.13, Mali-G52 g29p1-12eac0. Base do jogo `0433d6e3`, ramo local WSL `linux-arm64`.

## Boot do candidato 45bec484

- A rodada de 25 s tentou abrir o plano logo após `systemctl stop emulationstation`. O driver retornou `-3` e a swapchain ficou vazia. RSS de 539.736 KiB. [Logs](tw2de-vulkan.EhjJPC/).
- Com espera de 5 s após a parada do serviço, o mesmo ELF abriu o plano 0 e a swapchain 1024×768, criou o pipeline de apresentação e alocou os quatro conjuntos fixos para captura e saída ao painel. A variante remota usada nessa rodada tinha prazo fixo de 120 s, apesar de receber o parâmetro de 25 s. Pico de RSS de 653.208 KiB (638 MiB), 192 MiB VMA local antes da swapchain. Houve zero draws de GPU. TERM encerrou o jogo com status 0. [Logs](tw2de-vulkan.DA0xCm/).
- A espera entrou em [boot-vulkan-rg43h.sh](../scripts/boot-vulkan-rg43h.sh), que respeita `W2_VK_TEST_SECONDS`. O original ficou com sufixo `.before-display-release`. O resultado sugere uma corrida na liberação do painel. Há uma rodada por configuração.

## Shaders reais do jogo

O cache WSL de um boot local forneceu 42 vertex shaders e 95 pixel shaders. A lista de pipelines copiada do aparelho continha dez pares distintos com os dois estágios. Todos os 137 módulos passaram em `spirv-val --target-env vulkan1.2` e os dez pares ligaram com `glslangValidator -V -l`.

A adaptação experimental reaproveita o GLSL do XenosRecomp após o `BoundTexturePass`. Troca os identificadores de vértice e instância pelos equivalentes Vulkan e preserva as consultas de tamanho e as operações de filtragem nos helpers de texturas fixas. O set 0 usa imagens e samplers separados, que o Plume expõe. Os helpers recebem os dois objetos e constroem o sampler no ponto da operação de imagem. O set 1 recebe os buffers. O teste fixa os valores padrão das especializações e consulta as dimensões da imagem em vez de usar a UBO auxiliar de tamanhos do deko3d.

O Mali criou os módulos, o layout, os dois conjuntos de descritores e o pipeline para VS `19c290f0acdbf138` e PS `bea67aee6795a005`, com 26 atributos, a stream auxiliar zerada, as cores e profundidade da entrada registrada, e 17 descritores. O verificador usou estado de blend e profundidade simplificado e não submeteu comandos de desenho. Rodou com o EmulationStation ativo e volume 30%. [Log e hashes](rg43h-xenos-pipeline.log).

## Reproduzir

Os scripts estão em [xenos-spirv](xenos-spirv/). Eles geram shaders e executável em `~/witcher2/xenos-spirv-probe` no WSL. Os shaders extraídos ou derivados pertencem aos dados do jogo e ficam fora da entrega.

1. Deixar a lista registrada no console, `~/witcher2-native/shaders/pipeline_list.txt`, disponível localmente como `~/witcher2/xenos-spirv-probe/pipeline_list`.
2. No WSL, executar nessa ordem `extract-xenos-glsl.py`, `probe-xenos-spirv.py`, `link-xenos-spirv.py`, `prepare-xenos-mali.py` com Python 3. O extrator aceita o caminho base do cache como primeiro argumento. O padrão usa o cache em `~/witcher2/runtime-deps/overlay/usr/lib/aarch64-linux-gnu/shaders/`.
3. Rodar `build-xenos-mali.sh` com Bash. Executar o verificador ARM64 no aparelho com `./xenos-mali native.vert.spv native.frag.spv`.

## Próximo corte

Integrar ao reNut o par validado com os buffers e slots reais do draw. Nos descritores fixos, a ordem de escrita do Plume segue a ordem de adição das faixas ao builder, enquanto o GLSL usa o número de binding. Por isso, mapear explicitamente os dois índices ao preencher o conjunto. Só habilitar o caminho do jogo quando resolve e apresentação estiverem ligados. Validar o primeiro quadro por captura, os tipos de textura restantes, os estados do pipeline e as especializações antes de avaliar desempenho.
