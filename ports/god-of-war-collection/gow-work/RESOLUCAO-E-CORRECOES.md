# God of War Collection no RG52 Mini — inspeção de 13/11/2026

Inspeção somente de leitura por SSH em <IP-do-console>. Nenhum arquivo do port foi alterado.

## Resolução e proporção

- `NEXTOSSETTINGS.txt` e `defaults/NEXTOSSETTINGS.txt`: `video.aspect=auto`.
- Log: `owner_aspect=auto present_aspect=fill`.
- Superfície do menu Vita: `960x544`, confirmada por `[gxm] surface` e `[SURFACE]`.
- Log: `[RESOLUTION] enabled=0 logical=720x408 storage=720x408 scope=exact-GoW1 main-size-only`. Os valores 720x408 pertencem a uma opção desabilitada; não demonstram a resolução ativa de GoW1.
- Não foi encontrada uma imposição de 4:3 ou 640x480 nos scripts/configurações examinados. Nenhuma trava desse tipo foi removida porque não está presente.
- O jogo termina antes da apresentação; não há validação visual da proporção, da rotação ou da resolução final no painel.

## Correções locais comparadas

- `Claude-contexto/projetos/MH3-RG52/Monster Hunter Tri.sh`: já substitui escolhas fixas de 640x480 e widescreen desligado por decisões dinâmicas. Implementação específica do runtime MH3/SDL3; não é aplicável diretamente ao loader Vita.
- `Claude-contexto/projetos/PortRotationFix/PortRotationFix.sh`: troca para bibliotecas do firmware em ports com o layout esperado de `run-native.sh`. O port GoW usa nxrun e já carregou o Mali do firmware; esta correção não resolve a recusa de capacidade de profundidade.
- `Claude-contexto/projetos/FIFA14-RG52/FIFA14 libzip Fix.sh`: resolve libzip ARM32 e mapa de controle do root. O GoW passou da carga das bibliotecas e parou em outra fase.
- `apkport/apkport/templates/apkport-env.sh`: detecta painel vertical e seleciona Mali/SDL do firmware. Serve de referência para outros launchers, mas não substitui o contrato de profundidade do backend GoW.

## Bloqueio confirmado

`[DEPTH-CAPABILITY] provider=0 depth_texture=1 depth24=1 packed=1`.

`GXM_FATAL: depth format=01266000 zls=013770ef: unproved mapped provider/depth texture capability`.

Biblioteca carregada: `/usr/lib/arm-linux-gnueabihf/libmali-bifrost-g52-g13p0-gbm.so`.
SHA-256: `91dbe46657209b8e20ef4445fb84bcadb6e3ff76f4ccf0777dc80b0255b84b37`.

O log de atributos half também informa `loaded library SHA256 not approved`. O runtime selecionou `mali450-v1` automaticamente. A aprovação de capacidades e a seleção de perfil precisam ser examinadas no fonte do backend; a presença das extensões OpenGL por si só não comprova a equivalência de comportamento exigida pelo jogo.

O pacote original protegido por senha foi listado, mas não inclui fontes C/C++ do runtime. As árvores públicas consultadas não forneceram esse fonte específico. Log preservado em `console-log.txt`.
