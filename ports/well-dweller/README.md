# Well Dweller no RG52 Mini (dArkOS), a partir do APK Android

Estudo pessoal. **Não distribuir** o APK nem os arquivos do jogo (`lib/`, `romfs/`).

## O que é
O APK `com.welldweller.port` traz:
- `libwelldweller_loader.so` (ELF Android): um carregador que emula as chamadas do Nintendo Switch (`nn::os/hid/fs/audio...`, 378 funções) e desenha com GLES3.
- `libwelldweller_game.so` (módulo `RMOD`): o jogo de GameMaker compilado (YYC) para Switch.
- `assets/romfs/`: os dados (`game.win`, `audiogroup_*.dat`, `translations.ini`).

O `wdloader` (este projeto) faz o papel do Android: carrega o `libwelldweller_loader.so` com o carregador de ELF e as pontes bionic→glibc do **gmloader-next** (GPLv2, `third_party/`), imita a `MainActivity` (as 9 funções nativas em `docs/jni-natives.txt`) e entrega a janela, o áudio e o controle do SDL2.

| Peça | Arquivo | O que faz |
|---|---|---|
| Entrada | `src/main.cpp` | lê `wd.cfg`, abre a janela GLES3 do SDL, carrega o `.so`, chama `nativeSetActivity`, `nativeSetSurface`, `nativeStart`, repassa botões/analógicos (`nativeSetButton/Stick`), Select+Start sai |
| EGL | `src/egl_bridge.cpp` | o jogo pede display/superfície/contexto via `dlopen("libEGL")`: responde com os do SDL e faz o `eglSwapBuffers` virar `SDL_GL_SwapWindow` |
| Android | `src/android_shims.cpp` | `ANativeWindow_*` (6), `__android_log_print`, `AAudio` (25) tocado pelo áudio do SDL |
| Port | `port/WellDweller.sh`, `port/welldweller/` | lançador para `/roms/ports`, `setup.sh` extrai do APK, `wd.cfg` |

## Estado (08/11/2026)
- **Roda no RG52 Mini:** compilado no aparelho; o jogo inicia (nnMain), cria o contexto GLES3, abre o
  áudio e fica a **~60 fps** (contagem de `eglSwapBuffers`), ~930 MB de RAM, 18 threads.
  Ainda **não confirmado na tela** pelo Bruno, nem controles, som e saves.
- O que foi preciso além do esqueleto (tudo em `src/` e `patches/`):
  - `nativeStart` é (módulo, romfs, save) - o loader escreve isso no log;
  - libc que o gmloader-next não tem: `open/openat/fcntl/ioctl/statvfs/getrandom/syslog/__register_atfork/dladdr`,
    `strerror_r` POSIX (`__xpg_strerror_r`), libm inteira (`src/libm_table.cpp`);
  - `R_AARCH64_TLSDESC` no carregador de ELF, com TLS **por thread** (`patches/gmloader-next-tlsdesc.patch`);
  - o nosso log vai para uma cópia do stderr: o jogo põe o fd 2 num pipe e o esvazia por `__android_log_print`;
  - `dlopen` do próprio loader, `eglGetProcAddress` na ponte (o loader exporta wrappers com os nomes do EGL
    e caía nos dele mesmo: `call_once` recursivo), GLES3 vindo do driver Mali (só nomes `gl*`/`egl*`);
  - mutex/cond robustos (`trylock`, `clockwait`, inicializadores do bionic) em `src/libc_extra.cpp`.

## Como testar no RG52 Mini
1. Copiar esta pasta inteira para o aparelho, por exemplo `/roms/ports/welldweller-src/`.
2. Pelo SSH: `bash /roms/ports/welldweller-src/tools/build-on-device.sh` (instala g++, python3-clang etc. com `apt`: **muda o sistema do aparelho**).
3. Copiar `port/WellDweller.sh` e `port/welldweller/` (já com o `wdloader`) para `/roms/ports/`, e o APK para `/roms/ports/welldweller/`.
4. Abrir pelo ES (Ports → WellDweller) ou, pelo SSH, `cd /roms/ports/welldweller && ./wdloader -c wd.cfg`.
5. O log fica em `/roms/ports/welldweller/log.txt`.

## O que ainda não sabemos (ler no log, nesta ordem)
1. **Imports que faltam:** o gmloader-next avisa símbolos não resolvidos ao carregar. Cada um vira uma função nova em `src/`.
2. **Ordem dos 3 textos de `nativeStart`:** usamos `romfs, save, game` (leitura do código Java). Se o log do loader reclamar de caminho, trocar `start_order` no `wd.cfg`.
3. **Chamadas para o Java:** o loader pode pedir métodos da `MainActivity` (vibração, áudio...). O JNI falso do gmloader-next devolve vazio, e o log mostra quais foram pedidos.
4. **Botões:** mandamos os bits do `nn::hid::NpadButton` (A=bit 0, B=1, X=2, Y=3...). O loader escreve `btn=0x...` no log: conferir. `swap_ab=1` troca A/B.
5. **Tela:** o painel do RG52 é vertical. A janela pede o modo do desktop do SDL, que no dArkOS do RG52 já é paisagem 1280x720 (o SDL gira com RGA).
6. **Memória:** os dados ocupam ~700 MB. O RG52 tem 2 GB.

## Origem dos dados usados no estudo
`docs/imports.txt`, `docs/exports.txt` e `docs/jni-natives.txt` foram gerados do APK (`Downloads\Well-Dweller.apk`) só por leitura.
