# Canário Bionic em tpidr_el0+40 sobrescrito pelo glibc

- Data: 03/12/2026, RG43H Pro (dArkOS glibc 2.41), <IP do console>.
- Sintoma: com o build limpo (`53f367…`) o usuário abriu pelo menu: `__stack_chk_fail` em `Pasta::SDLApplication::initWindow`+0x280 (aborta).
- Causa: `initWindow` lê o canário com `mrs x21, tpidr_el0; ldr x8,[x21,#40]` (slot TLS 5 do Bionic). No glibc aarch64, tp+16 em diante é TLS
  estático (executável e depois as libs); tp+40 pertencia a alguma lib (Mali/SDL) e mudou durante `SDL_GL_CreateContext`.
- Correção: `__thread uintptr_t bionic_tls_reserve[8] aligned(16)` em `main.c` (primeiro objeto). `readelf -sW` confirma offset 0 no PT_TLS (tamanho 0x48, alinhamento 0x10) → cobre tp+16..tp+80.
  Original: `build/wonderboy.before-tls-20261203` e no console `/roms/ports/wonderboy/wonderboy.before-tls-20261203`.
- Binário novo: SHA256 `41cb7dde8537eb376ccb6f2fba7964d09199f5af711cda33c852516082935ec6`.
- Resultado: `scripts/run-test.sh` (CAP=kms, 45 s): sem crash, 37 texturas carregadas, RSS 438→478 MB, threads `SDLAudioP1` e Loading/Saving vivas.
  Captura `captures/tls1/shot-35.png`: menu principal (play/gallery/options) em tela cheia 1024x768. Morto pelo teste no fim.
- Limites: imagem só por kmsgrab (sem confirmação do usuário); som, controle, gameplay e saves não verificados.
