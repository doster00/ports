# RDR / RG52 Mini — retomada em 16/11/2026

Projeto: `D:\Projetos\ports\rdr-port`. Dados de análise: `D:\Projetos\ports\rdr-work`.
Console confirmado por SSH: `ark@<IP-do-console>`, hostname `rg52mini`, aarch64, 1968 MiB RAM, glibc 2.41.

## Evidência recuperada

- `plan.json`: `needs-work`, rota `so_loader`, NativeActivity arm64.
- A memória do Claude estava desatualizada: o último binário já havia testado `res_scale=1.0` e criado a swapchain 1280x720 com retorno 0.
- Fonte `rd_main.cpp` local e remoto tinham SHA256 `1aa677f4e237e306d0f484227e5dae5a5c439f787c58cf9a3a38e952c337b149`.
- Captura anterior `/tmp/rd-40.bmp`: preta (inspecionada visualmente).
- Contagem de apresentações de 21–30 fps não comprova imagem nem jogo funcional.
- O log registra falha de áudio Bink/OpenSL mesmo havendo inicialização AAudio; não afirmar áudio completo.

## Teste de apresentação alternativa

Executado por `rdr-test-fake.sh`, 35 segundos, com configuração temporária: `wsi=fake`, `res_scale=1.0`, 1280x720.
Artefatos no aparelho: `/home/ark/rdr-codex-0YcsIe/` (`previous.log`, `fake.log`, `fake.cfg`, `frame.bmp`).
Captura local: `rdr-fake-frame.bmp`, quadro lido da GPU pelo caminho alternativo; também preta.
O teste enfraquece a hipótese de falha exclusivamente na apresentação nativa/rotação, sem provar a causa.
Saída por timeout, menu EmulationStation restaurado e confirmado ativo. Binário instalado preservado.

## Instrumentação em andamento

`src/vk_bridge.cpp` ganhou logs `RD_DIAG` para contagem de desenhos, render passes e resultados de criação de pipelines/shaders.
Backup local: `src/vk_bridge.cpp.before-diag`. Teste por `rdr-diag-test.sh` usa binário de `/home/ark/rd-build`, sem substituir `/roms/ports/rdr/rdloader`.
Não há port funcional ou pacote distribuível. O build nativo no sistema glibc 2.41 exige auditoria de símbolos e build compatível <=2.30 antes de distribuição ArkOS.

## Bloqueio confirmado depois da instrumentação

- Build de diagnóstico compilou. Teste de 45 s em `/home/ark/rdr-diag-a4jK59/test.log`: 2583 chamadas de criação de pipelines, erros -3; contadores de desenho direto/indexado permanecem zero. Não foram contadas todas as variantes indiretas.
- Validação Khronos extraída, sem instalação global, em `/home/ark/rdr-validation`. Teste de 20 s em `/home/ark/rdr-diag-W72j1d/test.log`.
- Validação acusa `RuntimeDescriptorArray`, `SPV_EXT_descriptor_indexing`, `UPDATE_AFTER_BIND` e `PARTIALLY_BOUND` sem suporte/habilitação adequada.
- `vulkaninfo` do driver Mali-G52 (API 1.3.303) informa `descriptorIndexing=false`, `runtimeDescriptorArray=false`, indexação não uniforme e recursos de atualização após bind falsos.
- `vk_bridge.cpp` anterior anunciava artificialmente `VK_EXT_descriptor_indexing` e removia a extensão em CreateDevice. Seu comentário de que os recursos existiam por promoção ao core 1.2 está contradito pela medição do aparelho.
- Evidências locais: `rdr-validation.log`, `rdr-gpu.txt`, `rdr-pipelines.log`.
- O problema não se resolve só reduzindo resolução: é necessário investigar um renderer do jogo sem esses requisitos, tradução real de shaders/descritores ou outro driver com suporte medido. Não anunciar recursos inexistentes como solução.
- Menu restaurado e confirmado ativo; binário em `/roms/ports/rdr/rdloader` preservado. Builds diagnósticos estão em `/home/ark/rd-build`.
- Auditoria do build nativo: exige símbolos até GLIBC_2.38, incompatível com alvo genérico ArkOS <=2.30. Não distribuir esse build.

## Continuação solicitada pelo usuário

Usuário pediu registrar tudo para Claude e persistir até imagem real. Memória `rdr-port.md` e índice `MEMORY.md` atualizados, original preservado como `.before-codex`. Cópias deste relatório e logs em `rdr-port/docs`.

- Shaders iniciais capturados no aparelho em `/home/ark/rdr-shaders` (dados do jogo, não distribuir). Ferramentas SPIR-V extraídas em `/home/ark/rdr-spirv`.
- Shader 1 declara RuntimeDescriptorArray mas não tem OpTypeRuntimeArray. Shader 8 (`PS_Textured`) usa arrays reais de imagens e samplers, com índices de buffers uniformes.
- Experimento `RD_TRIM_UNUSED=1` remove capability 5302 e extensão apenas quando não há OpTypeRuntimeArray/outras capacidades de indexação. Teste `/home/ark/rdr-diag-jaO7nh`, 35 s: ainda pipelines -3, captura preta. Desligado por padrão.
- `RD_SHADER_DUMP` captura até 32 shaders, desligado por padrão.
- Teste layouts `/home/ark/rdr-diag-90U1Gr`, 12 s: jogo pede quatro bindings de 16384 imagens cada; dois de 64 samplers; 128 imagens combinadas; 128 storage images. Todos usam UPDATE_AFTER_BIND.
- Driver: máximo por estágio 256 sampled images, 128 samplers, 21 storage images. Indexação dinâmica uniforme de sampled images é suportada, mas isso não torna arrays gigantes compatíveis.
- Não basta mudar OpTypeRuntimeArray para array fixo: precisa remapear descritores e índices ou encontrar outro caminho gráfico. Nenhuma alteração dos dados originais foi feita.
