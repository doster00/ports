# Shaders Vulkan de resolve com bindings fixos

11/12/2026, WSL, branch local `linux-arm64`, base `0433d6e3`.
Build Release Linux ARM64 com `W2_NULL_GPU=OFF`. Refer?ncia nula
`tw2de-headless-31f800f8` preservada. Originais de `tw2de_linux.cmake` e
`backend/video.cpp` guardados com sufixo `.before-fixed-resolves`.

- O CMake gera as quatro variantes de `shaders/vulkan/resolve.frag`
  (cor e profundidade, com e sem MSAA) e executa `spirv-val --target-env vulkan1.2`.
- O set 0 segue o layout da apresenta??o: imagem em 0, sampler em 1 e stencil
  em 2 para o resolve de profundidade. O push constant mant?m a ABI de `UtilityPush`.
- Para MSAA, o reNut cria imagens Vulkan com o n?mero de amostras em
  `render/surfaces.cpp`. O shader usa `texture2DMS` e consulta a amostra
  no mesmo pixel. A variante deko3d usa coordenadas expandidas numa imagem 2D.
- `cmake --build out/linux --target tw2de -j 6` concluiu o link.
  SHA-256 de `out/linux/tw2de-vulkan`:
  `e3ae061f9a2655cc9f94fa8236c9933ece6b85bfd9b98b5d5b5fd8b2a8991588`.
  SHA-256 de `resolve.frag`:
  `ec7aa3571dbbde1faa64e6831f78549105f36e1227cf682b79d245e2c9ddf5d2`.
- A inicializa??o tenta criar os m?dulos de cor e os pipelines de profundidade
  antes da trava de renderiza??o. O c?digo de submiss?o dos resolves ainda
  usa tabelas bindless. O endere?o registrado respondeu ao ping e recusou SSH.
  Resultado local. Cria??o dos pipelines no Mali, primeiro quadro e RAM com draws pendentes.

Pr?ximo teste com o console acess?vel: validar o marcador
`Fixed-binding Vulkan color resolve shaders and depth resolve pipelines ready`.
Em seguida vincular os descritores reais dos resolves, retidos at? a fence,
e ligar ao reNut o caminho dos draws com bindings fixos.
