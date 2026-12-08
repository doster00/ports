# Gunbrella (Switch 1.0.5) no R36S — estado

Atualizado em 07/12/2026 (sessão parada pelo usuário). Alvo: R36S (ark@${CONSOLE_IP}, dArkOS, Mali-G31, 895 MB).
Registro completo: `experiments/2026-12-07-r36s-boot-e-gpu.md`.

## Resumo
| Item | Estado | Evidência |
|---|---|---|
| Triagem | GameMaker YYC AArch64 + `opengl` (EGL/GLES), **não NVN** → runtime do Crypt Custodian | `swpkg.py nso` |
| Boot → título | **ok por captura** (abertura, título, menu) | `captures/t2/shot-40.png` |
| Título → jogo | **ok por captura**: Start → dificuldade → New → introdução jogável | `captures/t3/shot-125.png`, `captures/game-q8/shot-150.png` |
| Som | audout 48 kHz, amostras não nulas, sem underrun; **não ouvido** | `AUDOUT_HOST_PROFILE` |
| Controle | injeção BTN_EAST (= A do Switch) avança menus; **não testado por pessoa** | `reports/inject.log` |
| Saves | não testado | |
| Memória | RSS ~510 MB, sem OOM | `reports/mem.log` |
| Desempenho | GPU + calor. Jogo 13,7 → ~21–22 fps (jogo a ~1/3 da velocidade) | experimento acima |
| Binário no aparelho | `gunbrella-nx` sha256 `2a4a664b…` (= `build/bin`) | |

## Ajustes no runtime (todos em `src/tools/build.py` + `src/cc/`)
- Applet Controller Support versão 8; `CC_STEPS_ADDR` no lugar do endereço fixo do CC.
- `gb_shaders.h`: `GB_PALETTE_FAST` (padrão, idêntico), `GB_BLOOM_Q=n`/`GB_BLOOM_OFF=1`, `GB_FOG_LITE=1|2`
  (`GB_FOG_FAST` padrão e `GB_FOG_HASH` não rendem nada).
- `gb_diag.h`: `GB_FBO_STATS=1` (trocas de FBO), `=2` (rastreio), `=3` (GPU por pass/draw + fonte dos programas), `GB_DIAG_FRAME`.
- Teste: `dist/test/run-test.sh` com `GB_CLOCKS=1 GB_GPU_MHZ GB_CPU_MAX_MHZ` (port_clocks do Infernax), temperatura no `mem.log`.

## Próximo (em ordem)
1. Medir, a partir de ≤ 68 °C (`scripts/matrix.sh` já tem C, D, E): C `GB_BLOOM_OFF=1`, D `+GB_FOG_LITE=2`,
   E `GB_BLOOM_OFF=1 GB_FOG_LITE=1 CC_FRAMESKIP=1` (o `XX_FPS` conta passos de jogo também nos quadros pulados).
2. Escolher o perfil do R36S e pôr no `dist/Gunbrella.sh` (já adaptado; hoje `CC_TEX_HALF=1 GB_BLOOM_Q=8 GB_FOG_LITE=1`
   + clocks; **não instalado** no aparelho nem testado pelo ES).
3. usuário: imagem na tela, som, controle, saves. Depois: zip sem dados do jogo.

## RG43H — instalado no cartão (07/12/2026 noite), não testado
- `ports/gunbrella` (bin `2a4a664b`, `data/` = `build/guest` + `gamedata/switch/romfs.section`, md5 do romfs = R36S) + `Gunbrella.sh`
  (o `dist/` com Select+Start pelo `exitwatch.py`; original em `dist/Gunbrella.sh.before-exitwatch`). Com 2 GB o perfil leve
  do R36S (CC_TEX_HALF/bloom/névoa/clocks) não liga. Próximo: usuário abrir pelo ES; imagem, som, controle, saves.
