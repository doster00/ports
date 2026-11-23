# Skul: The Hero Slayer 1.9.1

O instalador local `skul_the_hero_slayer_v1.9.1.run`, em Downloads, contém uma build Linux x86-64 com Unity 2020.3.34f1 e Mono. A extração de trabalho está em `game-full/Skul The Hero Slayer`. O instalador foi lido como arquivo.

A receita `port.toml` usa a rota Android ARMv7 do pmunity com o player oficial da mesma versão, extraído por `pmunity player fetch`. O setup converteu 133 shaders para GLES 3 e verificou o cabeçalho dos 184 bundles. O perfil inicial usa 16:9, até 960×540 e as texturas originais. `build-location.txt` indica a pasta com a build de teste no WSL. `build.log` registra a conversão.

O port está instalado no RG52 Mini em `/roms/ports/skul-linux`, com launcher `/roms/ports/Skul.sh`. Os hashes SHA-256 do APK, do host, do player e dos dois maiores bundles conferem com a build local.

O teste no RG52 confirmou saída de vídeo em 960×540. A captura `rg52-shot-1.png` mostra `[SteamPlatform] SteamAPI_Init() failed`. O carregador desta edição seleciona SteamPlatform e encerra após a contagem de 15 segundos se a inicialização falhar. O EmulationStation voltou após a saída do jogo. O teste terminou antes do menu. `rg52-log.txt` tem a sessão completa.

## Perfil local no RG52 Mini

`skul-local-profile.py` seleciona o perfil local do jogo a partir de uma cópia exata de `Platforms.dll`. O script conserva o tamanho e o alinhamento das entradas do APK e atualiza o CRC. O perfil grava em `data/external/editor.dat` e desativa cheats, compras e ativação de DLC. No console, `Skul.apk.steam-original` guarda a build anterior.

A primeira abertura teve tela preta até a entrada de um botão e a conclusão da carga. O comando Start foi enviado por volta de 80 s e a primeira cena estabilizou por volta de 100 s. O teste confirmou movimento, diálogo e gravação de `editor.dat`. A captura `rg52-local-shot-23.png` mostra o diálogo na primeira cena. Nessa cena, em 960×540, as amostras foram em geral de 42–49 fps, com cerca de 1,5 GiB de RSS e 129 MiB de swap no processo. O log está em `rg52-local-log.txt`.

## Pressão de memória

O teste prolongado no RG52 terminou em 418 s com código 137. O kernel registrou `Out of memory: Killed process 22368 (ua_host)` precedido por um aviso de OOM do driver Mali. Pouco antes, havia 72 MiB de RAM disponível, cerca de 248 MiB de swap do jogo e swap no cartão zerado. A sessão usava texturas originais.

O inventário com UnityPy confirma atlases RGBA32 de 4096×4096 com 64 MiB cada e grandes quantidades de BC7 nos bundles. Os números de inventário são do catálogo de recursos, não da carga simultânea. O log do Mali anuncia ASTC e não anuncia BPTC. O perfil a comparar primeiro é ASTC 4×4 na resolução original das texturas, preservando atlases de fontes, com renderização ainda em 960×540 para comparar a mesma situação.

## Build ASTC no RG52 Mini

`build-astc.sh` gerou a build a partir da cópia local. `astc-convert.json` registra ASTC 4×4, escala 1, preset fast e exclusão das texturas de fonte identificadas por nome. O pmunity registrou 3.374 texturas convertidas e 27 preservadas exatamente. A instalação anterior com texturas originais ficou em `/roms/ports/.skul-linux-before-astc`. A atualização verificou os hashes dos arquivos e comparou `editor.dat` antes de iniciar o jogo.

Em 960×540, a primeira área chegou a aproximadamente 890 MiB residentes, 0 MiB de swap do processo e 950 MiB de RAM disponível no console. A build anterior usava aproximadamente 1.550 MiB residentes nessa região. As amostras estáveis ficaram em torno de 45–50 fps, com quedas durante a carga. A captura `rg52-astc-shot-4.png` confirma a imagem em jogo. Os arquivos `rg52-astc-log.txt` e `rg52-astc-memory.log` registram a sessão inicial.

Bruno confirmou que passou da área onde a build anterior fechou. Na medição seguinte, o jogo estava a cerca de 48 fps, com 1.136 MiB residentes, 714 MiB disponíveis no console e 0 MiB de swap do processo. A build do RG52 excede a RAM física do R36S nesse trecho. Para uma variante RK3326, o perfil a testar é 640×360, texturas de cenário e sprites a 50% com ASTC 6×6 e atlas de fontes preservados. O R36S não respondeu por SSH pelo IP da rede local, então esse perfil segue sem teste físico.

## Build do R36S

O R36S voltou a responder pelo IP da rede local. O `build-astc.sh r36s` gerou uma build própria a partir da mesma fonte, com ASTC 6×6, texturas de cenário e sprites a 50% e 27 texturas preservadas exatamente. O `port.env` no R36S usa 16:9 a 640×360, alvo de 30 fps e buffer de upload transitório. A instalação conferiu os arquivos por SHA-256 e colocou `Skul.sh` e `skul-linux/` em `/roms/ports`.

O primeiro teste desenhou a área inicial em 640×360. Depois da carga, as amostras locais ficaram em cerca de 27–31 fps, 615–625 MiB de RAM no processo, aproximadamente 200 MiB disponíveis e 0 MiB de swap do jogo. Houve travadas durante a carga. O EmulationStation estava parado durante essa medição por SSH. A sessão ficou aberta para Bruno. Evidência em `r36s-shot-4.png`, `r36s-log.txt` e `r36s-memory.log`. As áreas seguintes ainda precisam de teste.

### Revisão de imagem e texto para o R36S

`build-astc.sh r36s-readable` usa ASTC 4×4 com preset medium e mantém a escala de textura em 50%. `skul-ui-text.cs` amplia os textos menores do TextMeshPro em 25% e o corpo dos diálogos em 50%, preservando os mínimos do ajuste automático. O APK passou no teste de integridade. Comparados com os originais redimensionados, quatro atlas grandes apresentaram menos erro de cor por pixel com 4×4 do que com 6×6.

`r36s-readable-build-location.txt` aponta para a build. A transferência foi retomada, os arquivos foram verificados no cartão e a instalação foi ativada com o save existente. A versão anterior ficou em `/roms/ports/.skul-r36s-before-readable`.

O castelo abriu em 640×360. A captura `r36s-readable-shot-7.png` mostra o HUD e um balão de fala legível. Após o carregamento, as amostras de cinco segundos ficaram em geral entre 25 e 28 fps. Uma amostra com travadas ficou em 21 fps. O processo chegou a 710 MiB de RAM residente, e o swap do processo passou de 160 MiB na zram. Os números estão em `r36s-readable-log.txt` e `r36s-readable-memory.log`. O corpo das conversas completas e o desempenho nas áreas seguintes ainda precisam de teste.

Ao abrir pelo menu de Ports do R36S, a tela de título ficou preta mesmo depois de o jogo estabilizar a 60 fps. O `ua_host` tinha o controle do DRM e a luz de fundo estava ligada. `r36s-panel-check-shot-4.png` registra um quadro preto antes de ele chegar ao painel. Um toque de START entrou no castelo e voltou a produzir imagem em `r36s-panel-check-shot-6.png`. O log da abertura anterior está em `r36s-black-screen-log.txt`. A causa de a tela de título ficar preta segue em investigação.

O teste em 4:3 usa `UA_ASPECT=4:3` e `UA_RENDER_SIZE=640x480` no `port.env` do R36S. `port.env.before-4x3` guarda o perfil anterior no cartão. O Capítulo 1 abriu, e `r36s-4x3-shot-4.png` confirma 640×480 no menu de configurações. O componente `UI.ScreenLetterBox` do jogo mantém faixas horizontais. As amostras no trecho medido ficaram em 20–24 fps. A primeira sessão avançou para a fase antes da captura do título. As medições estão em `r36s-4x3-log.txt` e `r36s-4x3-memory.log`.

Na segunda abertura em 640×480, sem entrada do controle, o jogo estabilizou perto de 60 fps e o quadro do título permaneceu totalmente preto (`r36s-4x3-title-shot-2.png`). A mudança para 4:3 não resolveu a tela de título. Log em `r36s-4x3-title-log.txt`.

`skul-fill-panel.cs` desativa as faixas de `UI.ScreenLetterBox` e o recorte da câmera de pixel art quando `SKUL_FILL_PANEL=1`. O APK verificado e o ajuste estão instalados no R36S. O Capítulo 1 preenche as 480 linhas do painel em `r36s-fill-panel-shot-3.png` e ficou em cerca de 20–23 fps após a carga. A tela de título continua preta até START. Os logs estão em `r36s-fill-panel-log.txt` e `r36s-fill-panel-memory.log`. O APK anterior ficou em `.Skul.apk.before-fill-panel` e o `port.env` anterior em `port.env.before-fill-panel` no cartão.

## Tela de título preta: corrigida no RG52 (22/11/2026)

Causa, por `UA_GL_TRACE`: na cena `Main` a câmera não tem HDR nem pós-processamento, então o `Renderer2D` do URP 10
desenha direto no `CameraTarget`. No player Android sobre o ua_host, os desenhos do título (arte de 4096x4096, textos)
caem num framebuffer sem cor (`fb1 = tex0 960x540 no colour buffer`), e a janela só recebe o clear preto. No jogo em
andamento a câmera usa textura intermediária R11G11B10 e copia para a tela, por isso funciona. Camadas do ua_host,
resolução e sRGB foram testadas e não mudam nada; a textura ASTC do título decodifica certa.

Correção: `skul-title-hdr.cs` (Mono.Cecil, `dotnet run skul-title-hdr.cs -- IN OUT MANAGED_DO_JOGO`) liga
`Camera.main.allowHDR` no início de `Scenes.Main.Start`. O Renderer2D cria a textura intermediária e o título aparece
(trace: `fb4 R11G11B10` + 24 desenhos em `fb0`). Aplicado no APK do RG52 com `apkrepl.py` (troca só o
`Assembly-CSharp.dll`, STORE alinhado em 4); o APK anterior ficou em `/roms/ports/skul-linux/.Skul.apk.before-title-hdr`.
Bruno confirmou a imagem no título. O R36S tem o mesmo problema e precisa do mesmo patch no seu `Assembly-CSharp.dll`.
