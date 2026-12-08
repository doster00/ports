# Absolum no RG43H Pro

- Atualizado em 04/12/2026. Objetivo: port local e primeiro teste de inicialização no aparelho.
- Entrada: `<Downloads>/Absolum [NSP]`. Triagem somente leitura via `python tools/switch/swpkg.py nsp <arquivo> --hash`.
- Base `0100A83022A22000`, v0, 1.954.812.752 bytes. SHA-256 `2d02c54710db7f38d87174d158cc87e077336b2f710578c5efcf7210d8150ea4`.
- Atualização `0100A83022A22800`, v655360, 849.376.845 bytes. SHA-256 `0d37c152beb2ea8c0b2f01626d2b00ff4f13c496e529a0d488618d8c50119f4f`. O manifesto aponta para o título base e todos os NCAs listados passaram na conferência de tamanho e hash.
- Aparelho: SSH com verificação de host em `<IP do console>` confirmou AISLPC RG43H Pro, `aarch64` e 2.015.628 kB de RAM total.
- Bloqueio: os NCAs estão cifrados. Sem ExeFS/RomFS já extraídos, faltam o build-id, a API gráfica e os dados necessários para montar o port. A rota Switch ARM64 ainda depende dessa identificação.
- Próximo teste: colocar o dump da própria cópia de Switch com atualização aplicada em `gamedata/exefs/` e `gamedata/romfs/`. Rodar `swpkg.py exefs` para conferir módulos, build-id e imports. OpenGL/EGL sugere testar adaptação do runtime NextOS. NVN exige avaliação separada.
- Alternativa de entrada: build Android oficial da [Playdigious](https://playdigious.com/press/absolum), a analisar com apkport se o usuário fornecer o pacote da própria cópia.
- Validação local limitada à estrutura dos NSPs e à integridade dos NCAs listados no manifesto da atualização. Nenhum pacote criado ou enviado. Inicialização, imagem, som, controle e saves pendentes.

## Android ARM64 no RG43H Pro (04/12/2026)

- Entrada para estudo: `Absolum-v1.0.163-full-apkvision.apk` em Downloads, 973.301.935 bytes, SHA-256 `d5f53ddd4f676bb18fcf707e17efed565f2c14519f9295569508c3672fd68d6b`.
- Ferramenta: apkport v2, commit `79084a1`, perfil `rk3562`. `analyze` completo e `plan` pela CLI falharam com `BadZipFile` por sobreposição na entrada `lib/arm64-v8a/libapkvsource.so`.
- `analyze --fast` identificou 21 bibliotecas ARM64 e a família Xamarin/Mono Android (`libmonodroid.so`, `libmonosgen-2.0.so`, `libxamarin-app.so`), com código nativo do estúdio em `libGuardCrushNative.so`. A variante exata do framework gráfico ficou indeterminada.
- O planejador chamado com o inventário rápido retornou `blocked`, rota `unsupported`. O inventário sinalizou `CHECK_LICENSE`, e a entrada `libpairipcore.so` foi confirmada. A presença desses marcadores não prova como a licença se comporta em execução.
- SSH com chave de host verificada em `<IP do console>` confirmou RG43H Pro, `aarch64` e 2.015.628 kB de RAM. Triagem somente leitura, sem pmunity e sem execução ou instalação do APK no console.
- Veredito: sem backend Android compatível no apkport e triagem profunda bloqueada neste repack. Uma cópia Android oficial e íntegra permite repetir a análise, mas a disponibilidade de um backend continua sendo condição para o port.

- Revalidado em 04/12/2026: SHA-256 identico ao registrado. A CLI repetiu BadZipFile, e o planejador com inventario rapido confirmou blocked / unsupported no RK3562. As alternativas do plano exigem build de PC. Sem novo teste no aparelho.

## Retomada pela versão de Switch (04/12/2026)

- NSP base e atualização v655360 reconferidos com swpkg.py nsp --hash: SHA-256 iguais aos registrados; os cinco NCAs da atualização conferem com o manifesto. O NSP base não inclui CNMT XML.
- Aggelos, Crypt Custodian e Well Dweller tinham ExeFS extraído e OpenGL/EGL identificado nos módulos. No Absolum ainda falta confirmar a API gráfica e o build-id.
- Entrada pendente: ExeFS e RomFS da cópia de Switch com v655360 aplicada. A busca nas pastas de projetos e Downloads não encontrou o dump. Nenhum runtime instalado e nenhuma execução nesta fase.

## Dump abs_out e execução no RG43H Pro (04/12/2026)

- Entrada: <Downloads>/abs_out (NSP base + v655360). NPDM 0100A83022A22000. Os 15 segmentos NSO do ExeFS passaram na conferência de hash. main build-id 9f578be276d7695a02e1560a690d8d534d92e602; sdk a5813da32d12ef17099152ca79c9b24d7dfdc2a3.
- Motor FNA/.NET NativeAOT, com FNA3D_Driver_NVN, SDL3 e Wwise. subsdk0 é multimídia e subsdk1 exporta EGL, mas o jogo usa NVN no renderizador principal. O teste com NextOS mapeou os módulos e parou com GUEST_SVC_BREAK 0x2a2 no SDK, antes de desenhar.
- Rota que abriu: DroidPlay Core f9c4792d com adaptação Linux/Vulkan do Animal Well e perfil local do Absolum v655360 derivado do perfil upstream de 1.1.2. Carrega main, subsdk0 e sdk. GLSLC de shaders.nx.bin: 182 shaders (82 vértice, 100 pixel), traduzidos para SPIR-V sem falhas do tradutor.
- RomFS recomposto para o diagnóstico NextOS: 3.810 arquivos e 2.016.526.076 bytes, SHA-256 86085007d808cf7f22966fbc9a0702db1072e5c4192b90a40e07247e2a534518 conferido no aparelho. DroidPlay usa os mesmos arquivos no mount em pasta.
- Primeiro título capturado por KMS no RG43H: binário 4e7ced50b4611b253514b976a9bae27a201c1bf92189f2cb5f682306726f9991, imagem invertida verticalmente (experiments/2026-12-04-nvn-screen.png). Janela 1920x1080 interna em painel 1024x768, log ~22 FPS no título.
- Instalado o lançador local /roms/ports/Absolum.sh e o host com correção vertical 53009c60b83bd28b7f31dc167748778099f535151e456c60ebc75adef4cb6012. O front usa Select+Start para sair. O aparelho registrou falha de inicialização do EOS e seguiu até o título em modo local.
- Validação do lançador instalado: captura KMS aos 50 s (experiments/2026-12-04-title-50.png) mostra título e diálogo da licença em orientação correta. Licença aguardando o usuário. Gameplay, controle físico, som e saves ainda pendem de validação manual.
- Referência reutilizável: D:/Projetos/claude/port-knowledge/entries/switch-nso-nativo.md.

## Depois de New Game no RG43H Pro (04/12/2026)

- usuário relatou lentidão e imagem invertida após New Game. No launcher instalado, host SHA-256 `53009c60b83bd28b7f31dc167748778099f535151e456c60ebc75adef4cb6012`, o log confirma cerca de 3 FPS após a introdução, com 320–386 ms de GPU em quadros da transição e backbuffer 1920×1080. Evidência: `experiments/2026-12-04-user-baseline.log`.
- Mesmo host com `DM_OPMODE=0` e configuração original em perfil temporário novo: backbuffer 1280×720, 5–7 FPS após a introdução. Capturas KMS confirmam seleção na orientação correta e cenário e personagens invertidos durante a fase, com HUD na posição correta. Evidências: `experiments/2026-12-04-handheld-fresh.log`, `experiments/2026-12-04-handheld-character.png` e `experiments/2026-12-04-handheld-gameplay.png`.
- Duas execuções em modo portátil com cópia do save existente fecharam ao entrar pelo menu Start: SIGSEGV em `main+0x294ea40`, endereço `0x4c`. O perfil temporário sem Save.bin chegou à fase. Evidência: `experiments/2026-12-04-handheld-existing-save.log`.
- No modo portátil com `backbufferScaling: 50` na configuração temporária, a fase manteve a apresentação em 1280×720, renderizou internamente em 640×360 e chegou a 11–12 FPS no início jogável. A imagem da fase continuou invertida. O quadro 4052 registrou 93,9 ms de GPU em 72 registros. Uma passagem de 640×360 levou 47,4 ms em 46 trechos e 310 draws. Evidências: `experiments/2026-12-04-handheld-scale50.log` e `experiments/2026-12-04-handheld-scale50-gameplay.png`.
- Launcher instalado e save original preservados. EmulationStation ativo e volume verificado em 30%. Próximo diagnóstico: localizar a composição do cenário no replay Vulkan, investigar as divisões da passagem e diagnosticar a falha ao listar o save antes de adotar o modo portátil.

## Correção experimental da inversão na primeira fase (04/12/2026)

- A captura `experiments/2026-12-04-handheld-scale50-gameplay.png` mostra cenário e personagens invertidos com HUD legível. No quadro 4052, a passagem #5 renderiza o cenário em 640×360 (310 draws). O primeiro draw da passagem #51, em 1280×720, compõe a cena antes dos draws do HUD. É um quad de seis vértices com VS `9ea68d1103c3122d` e FS `ca9ce01496c754a2`.
- `scripts/test-scene-flip-build.sh` aplica `v = 1 - v` na entrada do FS antes dos deslocamentos do filtro e valida o módulo com `spirv-val --target-env vulkan1.1`. SHA-256 do FS experimental: `e74eaeff4e4d5f1ab50df2531d8c6b7b872460e51efa0a1a9b9f9858737598db`. Host instalado: `53009c60b83bd28b7f31dc167748778099f535151e456c60ebc75adef4cb6012` (DroidPlay `f9c4792d9a86+dirty`).
- RG43H Pro, `DM_OPMODE=0`, escala interna 50%, New Game em perfil novo sem cópia do Save.bin. `scripts/test-scene-flip-console.sh` cria um diretório de shaders temporário com apenas o FS alterado. O replay identificou o mesmo par de shaders no primeiro draw da passagem #42 do quadro 2072 (8,32 ms). A captura KMS confirma cenário e personagens em pé, barra de Karl acima dele e HUD legível no canto superior esquerdo. Evidências: `experiments/2026-12-04-scene-flip.log` e `experiments/2026-12-04-scene-flip-gameplay.png`. O trecho após a introdução registrou 9–10 FPS. Os quadros 4052 e 2072 contêm cenas diferentes e não constituem um benchmark comparável.
- SHA-256 de Save.bin e Config.txt originais idênticos antes/depois. O shader instalado continua com SHA-256 `9010a9ccebd4385e3ec82f08aca9c1e5145c282036e6b6a023f4845fb8f34f67`. EmulationStation ativo, volume 30%. Confirmação no painel pelo usuário, modo padrão, outras fases, controle físico, som e carregamento do save existente seguem pendentes.
