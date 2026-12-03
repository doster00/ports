# NFS Carbon (XBE recomp de terceiros) — correção para RG43H/RG43V/RG52

Port de terceiros feito para o R36S (RK3326): `Need for Speed Carbon.sh` + `nfsc-carbon/` (binário `NFSC`,
sha256 `36d0d191…8c8a`, aarch64; recompilação do XBE da versão USA). Não é nosso; aqui fica só a correção.
Pacote atualizado: `patch/` (= `NFSCarbon-patch-RG52-RG43.zip` na área de trabalho do OneDrive), sem dados do jogo.

## Rotação no RG52 Mini em 01/12/2026

- O launcher carrega `libs/rg52rot.so` no processo `NFSC` quando existe um único conector ativo, DSI com modo 720×1280. O jogo recebe 1280×720 e o quadro é girado 270° antes do swap EGL. HDMI ligado, tela 4:3 ou quadrada e menu gráfico SDL2 seguem o caminho anterior. O patch mantém a correção EGL do Mali-G52 e a composição com o contador de FPS.
- `readelf` no NFSC `36d0d191…8c8a` confirmou imports DRM diretos. `experiments/rg52rot-carbon.c` cobre `drmModeGetConnector` e `drmModeSetCrtc` e reutiliza o shim `rg52rot.c` (`28f2a54a…cccb`) para GBM/EGL/GLES. `drmModeGetCrtc` continua lendo o modo físico para restauração. Build via `experiments/build-rg52rot.sh` no Ubuntu 26.04.
- Validação: `bash -n` e launcher com nove cenários simulados, incluindo DSI, HDMI, 4:3, tela quadrada, desativação e composição com FPS. DRM/GBM simulados e Mesa GLES confirmaram quadro lógico, scanout físico, sentido de 270° por leitura de pixels e restauração de framebuffer e scissor. O ELF AArch64 carregou com o NFSC via `ldd` no RG43H (glibc 2.41). `7z t` passou e a lista do ZIP contém seis arquivos do patch.
- SHA-256: shim `752c66e773c1ed56449ea93a4f157c993c90dc11fbf3a3bfad2ca42e8a8d6421`, launcher `8ad28223d5469c41d91cba4e4ccfe286c63b6d8c62126cf394a61bce2a60fdec`, ZIP `0018d84b4bd69f03f3db4ff1564aa598e9a81df7afb9cda0894331b4611c953c`.
- Não há RG52 Mini acessível para testar fisicamente. Falta abrir o jogo pelo menu Ports e confirmar menu principal e corrida na orientação correta. Reversão pelo launcher anterior (`experiments/Need for Speed Carbon.sh.before-rg52-rotation`) ou `NFSC_SKIP_ROTATION=1`. Referência: `port-knowledge/entries/rg52mini-sdl3-kmsdrm-rotation.md`.

## Estado em 01/12/2026 (RG43H Pro, $CONSOLE_IP, dArkOS trixie)

| Problema | Causa | Correção | Evidência |
|---|---|---|---|
| Pasta não aparecia/abria | tudo dentro de `ports/Need for Speed Carbon/` | mover `.sh`, `images/`, `nfsc-carbon/` para `ports/` | — |
| Fecha ao abrir, `EGL init failed (0x3000)` | libmali g29p1 (G52) sem plataforma em `eglGetDisplay` | `libs/libEGL.so.1` do Red Dead Revolver (sha256 `31cf4eaa…c094`) + bloco G52 no launcher | captura: abertura a 30 fps |
| "Menu grafico indisponivel" | pacote original (e o .7z) sem `carbon_glyphs.py` | recriado de `/usr/share/consolefonts/Lat15-VGA8.psf.gz` (bit 0 = pixel esquerdo) | captura do menu |
| Imagem ilegível | back buffer fixo 640x480 × `render_percent` (55% = 352x264); 1280x720 = 16:9 com faixas na tela 4:3 | `settings.toml`: auto, 100%, 30 fps (cópia do usuário em `settings.toml.doster00`) | captura do menu principal a 30 fps; corrida não medida |
| SELECT+START não fecha | PortMaster mapeia SELECT como back+guide (b8) | launcher tira o guide e roda `libs/exitwatch.py` (SELECT segurado + START 2x) | SSH: exitwatch ativo, exit 0; doster00 ainda não apertou |

`XBE_LOG=1` dá log detalhado (`display: …`, `gles: … fps`). Originais no console: `Need for Speed Carbon.sh.orig` (de fábrica)
e `.before-exit` (antes da saída). Patch do RDR também mostra a mesma família: `port-knowledge/entries/egl-getdisplay-rk3562.md`.

## Falta
- doster00: controle, som e fps numa corrida a 100% (se cair, perfil "Qualidade" 75%).
- Não testado no RG43V (~963 MB) nem em um RG52 Mini físico.
- Ideia não feita: atalho (ex. SELECT+L1) que fecha o jogo, abre o menu e relança (perde progresso não salvo).
