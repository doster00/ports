# RG43H Pro — superfície, swapchain e pipeline de apresentação Vulkan

10/12/2026, dArkOS 1.13, Mali-G52 g29p1-12eac0. O IP <ip-do-console> apresentou a mesma chave ED25519 já confiável do RG43H Pro no IP anterior. A identidade foi conferida com `HostKeyAlias=<ip-do-console>` e verificação SSH estrita. O modelo em Device Tree confirmou AISLPC RG43H Pro. O EmulationStation foi pausado durante cada teste e religado. Ao fim estava ativo, com Master em 30%.

| Candidato | Teste e resultado | Pico de RSS |
|---|---|---:|
| `2b56080b` | 120 s. Plume criou a superfície no plano 0, swapchain de 1024×768 e alvos de apresentação. O reNut interrompeu o setup nas tabelas bindless. [Logs](rg43h-vulkan-WylHQq/) | 648.580 KiB, 633 MiB |
| `407b303c` | 25 s. Repetiu a criação da swapchain. Criou também os módulos de shader, o layout e o pipeline de apresentação com bindings fixos. O setup parou antes dos draws do jogo. [Logs](rg43h-vulkan-4NPhvo/) | 558.568 KiB, 545 MiB |

- Cada rodada rodou com `SDL_VIDEODRIVER=dummy` e `SDL_AUDIODRIVER=dummy`, com scanout Vulkan direto e sem `W2_VK_DEVICE_ONLY`. O jogo encerrou normalmente após TERM. As durações e os caminhos de inicialização diferem. Nenhuma rodada rendeu quadros de GPU.
- O primeiro candidato usou a compilação descrita no [experimento anterior](2026-12-10-rg43h-vulkan.md). O segundo foi recompilado em `~/witcher2/tw2de_nx`, ramo `linux-arm64`, base `0433d6e3`, com `cmake --build out/linux --target tw2de -j 6`, `W2_NULL_GPU=OFF` e as dependências Plume/Volk já fixadas. SHA-256 completo do novo ELF: `407b303cd408dd34b706c8596304a75492e1424e85ab013635cdea6825963d6e`.
- O CMake compilou `gpu/shaders/vulkan/present_vs.vert` e `present_ps.frag` para Vulkan 1.2, validou com `spirv-val` e embutiu os módulos. `spirv-dis` mostrou apenas a capacidade `Shader` em ambos e, no fragment shader, set 0, bindings 0, 1 e 2. A fábrica Plume agora verifica os handles Vulkan antes de anunciar sucesso de criação. O reNut ainda não escreve esses descritores para apresentação real.
- Roteiro local: [boot-vulkan-rg43h.sh](../scripts/boot-vulkan-rg43h.sh). No console, executar `W2_VK_TEST_SECONDS=25 bash ~/witcher2-native/boot-vulkan-present-rg43h.sh ~/witcher2-native/tw2de-vulkan-407b303c /roms/ports/witcher2/assets` com o aparelho livre. O modo padrão usa 120 s.
- Para medir memória com renderização, ligar os descritores ao passe em `backend/present.cpp` com conjuntos que respeitem as fences, e portar as tabelas e o SPIR-V dos draws do jogo. A criação do pipeline e a criação da swapchain ficam demonstradas pelos logs. A imagem precisará de captura ou confirmação no aparelho.
