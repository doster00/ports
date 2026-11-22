# rdloader — Red Dead Redemption (Android) no dArkOS

Alvo: RG52 Mini (RK3562, Mali-G52, 2 GB). RG43V/RG43H Pro 1 GB: só tentativa, sem expectativa.
R36S (RK3326): fora.

## O que é o APK (16/11/2026)

- `rdr.apks` (6,7 GB): base.apk + 6 splits de Play Asset Delivery (data0/1, game0..3), todos *stored*.
- Pacote `com.netflix.NGP.Kamo` 1.58, repack APKVISION (`libapkvisionorg.so`, lado Java: não roda aqui).
- `librdr.so` (48 MB, arm64): NativeActivity (`ANativeActivity_onCreate`, `android_main`), Vulkan por
  `dlopen("libvulkan.so")` (188 vk*), som AAudio via Oboe (OpenSL de reserva), Swappy, Play Core
  (asset packs). Precisa de `libc++_shared.so` (carregado como segundo ELF convidado).
- Dados: `.rpf` (RPF6) e vídeos `.bk2` dentro dos splits; `setup.sh` gera `assets.idx` com o
  deslocamento de cada asset dentro do `.apks` (conferido no PC: assinaturas RPF6/KB2n/JPEG).
- Classes Java chamadas pelo nativo: docs/jni-strings.txt (NetflixSDKWrapper, CloudSaves, AppsFlyer,
  Swappy, Haptics, RdrVirtualKeyboard...). Aqui existem vazias: GetMethodID dá NULL, chamada dá 0.

## O que veio do Hades (src/)

| peça | arquivo | uso no RDR |
|---|---|---|
| loader ELF + pontes bionic (gmloader-next, GPLv2) | third_party/, patches/ | igual |
| Vulkan: superfície SDL p/ vkCreateAndroidSurfaceKHR, teste de superfície e queda p/ wsi=fake (v1.0.1) | vk_bridge.cpp, vk_fake.inc | igual |
| wsi=fake + thread de exibição + `touch /tmp/hdshot.now` | rd_main.cpp | igual |
| vkblock, texhalf, filemap, HD_BIGALLOC | vk_fake.inc, libc_extra.cpp | desligados no RG52; RG43V liga vkblock + fake |
| pin (2 threads mais ocupadas em núcleos próprios) | rd_main.cpp | genérico (por uso, não por nome) |
| tudo dentro do port | libc_extra.cpp `hd_port_path` | /sdcard, /storage/emulated/0, /data/data -> rdr/files/ |
| AAudio sobre SDL | android_shims.cpp | + funções que o Oboe busca |
| launcher: RAM/RK3326/painel, ES parado em 1 GB, log `[rdr]` | Red Dead Redemption.sh | igual |
| build no aparelho (g++ + venv libclang 16) | tools/build-on-device.sh | fora de ports (/home/ark/rd-build) |

Novo: `android_na.cpp` (ALooper/AInputQueue/eventos, AAssetManager sobre assets.idx, AConfiguration,
AssetPackManager, OpenSL "não suportado") e o ciclo da NativeActivity em `rd_main.cpp`.

## Ordem de depuração (AGENTS.md)

relocações -> construtores (libc++ e librdr) -> ANativeActivity_onCreate / android_main -> Vulkan
(instância, extensões: descriptor_indexing, extended_dynamic_state...) -> primeiro quadro -> áudio
-> controle -> saves. Uma fase por vez, log de cada tentativa.

## Riscos conhecidos

- **Netflix**: o nativo conversa com `NetflixSDKWrapper`. Se o jogo esperar uma resposta de assinatura
  para seguir, isso não é contornado aqui (mesma regra do Hades em 11/11). O repack é do APKVISION.
- **RAM**: jogo de mundo aberto em 2 GB. Medir com HD_BIGALLOC=1 antes de cortar texturas.
- **Vulkan do Mali G52 (g29p1)**: extensões que o RAGE pede podem faltar.

## Nada testado no aparelho ainda.
