# Estado do projeto

- Atualizado em: 2026-12-06
- Objetivo: executar Infernax no RG43H Pro e confirmar gameplay, imagem, áudio, controles e saves.
- Projeto: pasta local `D:\Projetos\ports\infernax`; sem repositório Git.
- Aparelho: RG43H Pro (RK3562, Mali-G52, 2 GB); firmware desta unidade não confirmado.
- Backend: Unity 2020.3.36f1 IL2CPP; DroidPlay NVN→Vulkan. Host AArch64 SHA-256 `68a9c55b69a16485ece4dd70c31db222cc4102cee92141bb40ec8a1de47ae00b`, Build ID `a89c3d5ed6821ec27862b8b098efaa1f69f34fb6`.
- Modo de exibição: launcher define `DM_OPMODE=0` quando não há override. Log confirmou `WindowCrop 0,0 1280x720`; swapchain do jogo continua em 1920×1080.
- Asset ativo: URP `m_RenderScale=0.75`, SHA-256 `e69a944ce6764e21051c5e98d1366286b050a6fe0782c9ed1236871012460d37`. Original preservado com SHA-256 `a9f44cca176812f78366874711f1ac6c89cd24f15cc2c3a4ce1d45dc3db3c278` em `build/console/ports/infernax/gamedata/romfs/Data/data.unity3d.before-urp075` e no console em `captures/urp-scale-075-20261206/data.unity3d.before-urp075`.
- A/B no RG43H: mesma cópia de save clonada (SHA-256 `c32acb715178b776eb7cd0b82b5ce1d19b3e5fa0a5795f135ee2330e78596074`), sem entradas, 180 s por rodada; cena limitada ao aviso inicial/tela-título. GPU p50 mediana caiu de 29,20 para 23,73 ms (−18,7%); p50 de quadro, 29,22 para 23,77 ms (−18,7%); apresentações, 33,1 para 39,8/s (+20,2%). É um A/B único, não ABBA; frequência da GPU não foi amostrada. Não extrapolar o resultado para gameplay.
- Temperatura SoC média: 71,74 °C (original) e 74,11 °C (0,75); CPU ficou em 2,016 GHz nas duas rodadas. Carga média de CPU foi 76,34% e 86,29% de um núcleo, respectivamente.
- Evidências: [registro do experimento](experiments/2026-12-06-urp-scale-075.md), capturas e telemetria em `captures/rg43h-20261206T012725Z/` e `captures/rg43h-20261206T013109Z/`.
- Estado do console após teste: EmulationStation ativo, Master em 30%, jogo encerrado, bind mount removido; bundle ativo e backup conferidos por hash.
- Ainda não confirmado: gameplay, controles físicos, áudio audível, saves em jogo e imagem vista pelo usuário. A captura local mostra a tela-título; log de áudio sem underruns não prova som audível.
- Próximo teste: repetir a comparação em gameplay, em ordem ABBA, registrando frequência da GPU e temperatura; então confirmar controles/áudio/saves no aparelho.

## R36S (06/12/2026)
- Port copiado para `/roms/ports/infernax` + `Infernax.sh`; host roda de `~/infx/infernax-nvn` (hashes conferidos). **Abre e roda sem recompilar** (libmali, Vulkan 1.0, SPIR-V 1.0, front DRM).
- 0,75: ~15–16 q/s (frame p50 ~63 ms) em menus e cutscene de abertura; RSS até 794 MB, swap até 485/511 MB (no limite), 75–81 °C; GPU do sistema em 520 MHz (cai a 400 com calor).
- 0,5: p50 ~54 ms, mas cena diferente (só menus) → sem conclusão. Gameplay não alcançado; imagem capturada (correta, 16:9 esticado), não vista pelo usuário.
- Registro: [experiments/2026-12-06-r36s-boot-baseline.md](experiments/2026-12-06-r36s-boot-baseline.md). Próximo: save com gameplay (ou DM_KEYS por segundos), ABBA 0,75×0,5×0,35, GPU 600, malisx2 + perfil.

## Port de terceiros comparado (07/12/2026)
- `<Downloads>/INFERNAX.zip` ("Port v2", 06/12): runtime próprio NVN→GLES (`infernax-nx`), render interno 480x270
  (`ZERO_RENDER_SCALE=4`), shaders GLSL ES pré-traduzidos, lote de sprites, GPU 520/DDR 666 fixos; declara 56 q/s no R36 Max 720x720,
  R36S não medido por eles nem por nós. Comparação: `D:/Projetos/claude/port-knowledge/entries/nvn-gles-vs-droidplay-vulkan.md`.
  Contém dados do jogo preparados: só estudo.

## Versão PC avaliada (06/12/2026)
- `<Downloads>/Infernax.v1.05.017.7z` (repack "Portable" de terceiros): Windows x64, Unity **IL2CPP** (`GameAssembly.dll` 42,8 MB + `global-metadata.dat`), D3D, Rewired, `steam_api64.dll` trocado por emulador de Steam (originais em `.bak`).
- Veredito: **sem rota** para o R36S (ROUTES.md: "Unity IL2CPP só Windows"); box64+Wine com 1 GB e Mali-G31 é inviável, e o repack traz contorno de DRM que não usamos. A rota Switch (acima) já abre no R36S; a versão PC não acrescenta nada. Nada extraído.
