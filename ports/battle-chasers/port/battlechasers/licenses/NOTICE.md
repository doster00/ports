# Avisos e licencas

## Jogo
DREDGE, seus arquivos, bibliotecas, arte, musica e saves pertencem a Black Salt Games. **Nenhum arquivo do jogo esta neste pacote**:
o usuario fornece os arquivos da propria copia Android. Este projeto nao e afiliado nem endossado por eles.

## dtr-loader (loader; licenca a confirmar com o projeto NextOS)
Loader Android/Unity do projeto NextOS. Sem modificacao. O codigo-fonte do loader nao foi lido por este projeto; confirme a
licenca e o codigo-fonte no repositorio original antes de redistribuir.

## libdtr-adapter.so (GPL-3.0-or-later)
Adaptador LD_PRELOAD para ports deste tipo; codigo-fonte em `adapter/dtr-adapter.c`.
O binario foi compilado deste fonte: `gcc -w -O2 -fPIC -shared -nostdlib -o libdtr-adapter.so adapter/dtr-adapter.c`
Texto da licenca: `GPL-3.0.txt`.

## runtime/ (bibliotecas de sistema, sem modificacao)
Copiadas de um firmware R36 Max (glibc 2.30); lista e sha256 em `runtime/manifest.json`.
glibc, alsa-lib e libudev: LGPL-2.1-or-later. libstdc++ e libgcc_s: GPL-3.0 com GCC Runtime Library Exception.
SDL2 e zlib: zlib. libdrm: MIT.

## Scripts (GPL-3.0-only)
Os scripts deste port sao adaptados do projeto `nextos_ports_android`.

## controls/gamecontrollerdb.txt
Banco de mapeamentos SDL_GameControllerDB (zlib), https://github.com/mdqinc/SDL_GameControllerDB

## Uso de IA
Este port foi gerado pelo portgen, feito com ajuda do Claude (Anthropic), e esta marcado como nao testado em aparelho.
