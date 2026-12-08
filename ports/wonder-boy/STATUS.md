# Estado do projeto

- Atualizado em: 2026-12-03 (noite)
- Objetivo e critério de conclusão: Portar *Wonder Boy: The Dragon's Trap* (APK `com.dotemu.wonderboy.dragonstrap` v1.1.0 + OBB FAT32) para o RG43H Pro (dArkOS, aarch64) com vídeo, áudio, controle e saves confirmados.
- Projeto / branch / commit: `D:/Projetos/ports/wonderboy` (sem git ainda)
- Aparelho físico, revisão e firmware: RG43H Pro (RK3562, 2 GB RAM, 1024x768, dArkOS glibc 2.41). Launcher corrigido instalado e EmulationStation restaurado, com volume de 30%.
- Backend, binário executado e SHA256/build-id: loader ELF próprio (`src/`, base `rush-rally-origins`) -> `build/wonderboy` (aarch64, linkado com `-lSDL2 -lGLESv2`, sysroot Debian 13). APK SHA256: `3f2a9187b7c4af60fcd8d085d39fbabd8ee00c5d7a9dfc1ce0be123fdc3c6729`
- Último resultado em 03/12: a pasta extraída estava incompleta. O launcher agora prefere montar o OBB original em modo somente leitura. Capturas no RG43H mostram a introdução e a primeira fase em modo retrô e moderno. Launcher `34dcc483…` e binário `21914f4d…` instalados e incluídos no ZIP. Detalhes em `experiments/2026-12-03-video-obb.md`.
- Originais: `build/Wonder Boy.sh.before-obb-priority` (local) e `/roms/ports/wonderboy/WonderBoy.sh.before-obb-priority` (aparelho).
- Controle integrado: mapa SDL efetivo confere com a disposição Nintendo, com A à direita, B embaixo, X em cima, Y à esquerda e Start/Select nos botões esperados. A acionou a confirmação por injeção. Os demais comandos aguardam teste com botões físicos.
- Validação: pacote verificado localmente, vídeo confirmado por captura no aparelho. Confirmação presencial da imagem, áudio, controle físico durante a fase e gravação/recarga de saves pendentes. Os saves existentes foram restaurados após o teste.
- Limitações e itens não testados:
  - Compilado contra `sysroot-trixie-arm64` (glibc 2.41, dArkOS RG43H); não compatível com ArkOS antigo (glibc <= 2.30).
