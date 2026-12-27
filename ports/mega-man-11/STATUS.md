# Estado do projeto

- Atualizado em: 15/12/2026 (só análise, nada construído)
- Objetivo: avaliar port da versão Switch de Mega Man 11 para RG43H Pro (2 GB).
- Dados: `<pasta-do-jogo>` — base `0100B0C0086B0000` v0 (2,29 GB),
  update v65536 (1.0.1), DLC de trilhas `…1001`. NSPs conferidos com `swpkg.py nsp` (tamanhos ok).
- ExeFS do update extraído com hactool 1.4 + chaves do console do usuário (só no scratchpad, nunca distribuir).
- `main` build-id `047fdd0c5af5f1c570d0d8f1b9e934b3`, módulo `RockElevenMasterReleaseNX.nss` (MasterRelease NX64, 13/07/2018);
  .text 8,1 MiB, .bss 9,3 MiB; `sdk` separado; 42 serviços (inclui irs, nfp/amiibo, web, ldn, friends).
- Engine: **MT Framework** da Capcom (classes `rShaderPackage`, `nNX::ShaderBinary`, `uAppEffect`…), não Unity.
- Gráfico: **NVN** (`nvnBootstrapLoader`, `nvnProgramSetShaders`). Shaders **pré-compilados** em `system\shader\ShaderPackage`
  (binário Maxwell); nenhum `#version`/GLSL no `main` (o caminho `shaders\src\GLSL.fx` é resto do PC de desenvolvimento).
  Falta conferir no RomFS se o pacote traz fonte (`tools/switch/nvn_extract_src.py`).
- Outras versões: PC Steam (x64, D3D11) → box64+Wine+DXVK sem rota no Mali; sem build Linux/Android.

## Veredito
Viável em tese pela rota Switch NVN (T2 NVN→GLES + tradutor Maxwell, como Pipistrello/Infernax-DANI, ou DroidPlay NVN→Vulkan),
**mas difícil e incerto**: é a primeira engine não-Unity nessa rota, shaders binários exigem o tradutor Maxwell, e a
qualidade dele ainda está sendo depurada no Pipistrello (cores erradas, 20 q/s). Alvo realista: RG43H (2 GB); R36S improvável.
Prioridade sugerida: depois do Pipistrello/Ninja Gaiden estabilizarem o tradutor.

## Próximo passo (se for retomado)
1. Extrair RomFS (base + BKTR do update, ver `graveyard-keeper/experiments/switch-t2/03-romfs-merge.py`) e medir tamanho/formato
   dos `.arc` e do ShaderPackage; procurar fonte GLSL embutida.
2. Subir o NSO no host T2/DroidPlay no RG43H até o primeiro `nvnProgramSetShaders` e contar shaders.
