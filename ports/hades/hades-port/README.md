# Hades no RG52 Mini (dArkOS), a partir do APK Android da comunidade

Estudo pessoal. **Não distribuir** o APK nem arquivos do jogo. O APK é um repack de terceiros (APKVISION).

## O que é o APK
- `com.hades.port` 1.7.4, só arm64, 3,6 GB. Não é um jogo Android nativo: `assets/Game.iOS.Netflix.arm64`
  é o executável **iOS** (Mach-O, 7 MB) da versão Netflix.
- `lib/arm64-v8a/libhades.so` (1,4 MB) carrega esse Mach-O, com runtime Objective-C próprio e um
  "mini-Metal" sobre **Vulkan** (shaders já convertidos numa tabela). Áudio por AAudio (FMOD no Mach-O),
  controle por `Pads.nativePadState` (JNI), 294 imports bionic.
- Os dados ficam dentro do APK (`assets/Content/...`: vídeos Bink 2,2 GB, áudio FMOD 750 MB, pacotes `.pkg`).

## O que o `hdloader` faz
Mesmo molde do `wdloader` (Well Dweller): o carregador de ELF e as pontes bionic→glibc do **gmloader-next**
(GPLv2, `third_party/`) carregam o `libhades.so`; `src/main.cpp` faz o papel da `MainActivity` e da `Pads`
(ordem de chamadas copiada do `onCreate`/`onResume`/`surfaceCreated`, ver `docs/dex-classes.txt`).

| Peça | Arquivo | O que faz |
|---|---|---|
| Entrada | `src/main.cpp` | janela SDL Vulkan, carrega o `.so`, `nativeClean`/`nativeStart(apk, files, log, "", w, h, escala, hz)`/`nativeSurface`, repassa botões e analógicos (`Pads.nativePadState`), Select+Start sai |
| Vulkan | `src/vk_bridge.cpp` | os ~80 `vk*` do jogo vão para o `libvulkan.so.1` do aparelho; `vkCreateAndroidSurfaceKHR` vira superfície do SDL (VK_KHR_display); tira `VK_KHR_android_surface` da instância e a devolve na lista de extensões |
| Android | `src/android_shims.cpp` | `ANativeWindow_*`, `__android_log_write`, `__system_property_get`, AAudio sobre o áudio do SDL |
| libc | `src/libc_extra.cpp`, `src/libm_table.cpp` | o que a tabela do gmloader-next não tem (herdado do wdloader) |

Botões (de `Pads.java`): bit A0 B1 X2 Y3 L1 4 R1 5 MENU 6 OPTIONS 7 L3 8 R3 9 UP 10 DOWN 11 LEFT 12 RIGHT 13 HOME 14;
eixos `[LX, LY, RX, RY, hatX, hatY, L2, R2]`.

## Estado (10/11/2026)
Nada compilado nem testado ainda. O RG52 Mini tem Vulkan 1.3 (Mali-G52, driver g29p1, camada `VK_LAYER_DARKOS_rotate`),
sem extensões de janela do X11/Wayland: só `VK_KHR_display`/headless, por isso a superfície vem do SDL.
Riscos: RAM (1,9 GB), CPU (4×A53), e tudo que o `libhades.so` pedir do Java pela JNI falsa (`Haptics`, `MainActivity`).

## Como testar
1. Copiar esta pasta para o aparelho (`/roms/ports/hades-src/`) e rodar `bash tools/build-on-device.sh`.
2. Copiar `port/Hades.sh` e `port/hades/` (com `hdloader`) para `/roms/ports/` e o APK para `/roms/ports/hades/`.
3. Abrir pelo ES ou `cd /roms/ports/hades && ./hdloader -c hd.cfg`. Log em `log.txt` e `game.log`.

## Estado (14/11/2026): roda
Boot até o menu em ~10 s, áudio ok, 60 fps na tela de carregamento, ~20–30 fps no menu (GPU/calor).
Correções que fizeram funcionar:
- **`funopen`** (`src/libc_extra.cpp`): o do gmloader-next era um stub que devolvia NULL, e o `libhades.so` abre
  todo arquivo do bundle iOS (dentro do APK) por ele. Sem isso o `Info.plist` sumia, o UIKit não criava janela
  e a splash da Netflix nunca aparecia (0 fps). Agora é `fopencookie` com as callbacks do jogo.
- **TLS** (`third_party/gmloader-next/loader/so_util.cpp`): `so_guest_tls` com `aligned(64)` ficava em tp+64 e o
  glibc punha o TLS do `libmali` no vão tp+16..63, onde o código bionic guarda o canário (tp+40): o compilador de
  shaders do Mali o reescrevia e o jogo abortava ("stack smashing detected"). Agora `aligned(16)`, 64 bytes reservados.
- **Analógicos** (`src/main.cpp`): Y negado e zona morta radial como `Pads.stick()` do APK (`hd.cfg`: `deadzone`, `flip_y`).
- **Direcional** (`src/main.cpp`): como `Pads.hatFromButtons`, o d-pad vai também nos eixos hat (4 = dir−esq,
  5 = cima−baixo). O `libhades.so` lê o hat primeiro; sem ele cai nos bits e converte −1 com `ucvtf`
  (sem sinal), então baixo/esquerda viravam cima/direita (o cursor do menu pulava para o fim da lista).
- **Carregamento** (`src/hd_patches.cpp`): o FMOD inseria/buscava ~8000 sync points do banco de vozes percorrendo
  uma lista ligada desde o início (quadrático, ~80 s). Dois desvios no executável iOS (anexar no fim; buscar de trás
  para frente) levam o "Launch" de 90 s para ~10 s. Conferem a instrução original antes; `HD_NOPATCH=1` desliga.
- **Cache de pipelines**: o jogo só o grava ao ir para segundo plano; o `hdloader` agora o grava em 1, 2,5 e 5 min
  (depois a cada 5) e ao sair, então as ~2000 pipelines não são recompiladas a cada abertura.
