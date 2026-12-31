# Ara Fell — estado (31/12/2026)

- **Versão:** `dist/arafell-ALPHA-1.zip` (SHA256 aca31123…e538, sem dados do jogo) = test04 + menu, atualização e envio de log. Instalada no R36S e publicada em 31/12 (`arafell-ALPHA-1`, pré-release).
- **ALPHA-1 no R36S:** menu abre e A inicia; a atualização da 1ª abertura leva ~4 min e apaga `setup/` e `donor/`; título por captura, ~59 imagens/s; Select+Start sai, ES volta; saves iguais; log enviado pelo menu (BXUA5D). O download da atualização pelo menu não foi testado neste port.
- `ua_host` 8791b57a…18f9f.
- **Jogo:** GOG Windows 1.0.3 (build 37575), Unity 2019.2.17f1 Mono → pmunity `android` armv7 (`last-armhf`). Console: R36S (dArkOSen, 640x480).
- **Resultado no R36S (medido):** ~60 imagens/s em jogo (59,6–59,9), título ~54; memória parada em 278 MB por 8 min;
  20 min na test03 sem queda (277→288 MB); GPU ~29%; ~80 °C. Carrega e grava, conversa, menu no Y, Select+Start sai e o ES volta.
- **Falta o doster00 conferir:** painel visto por alguém, **som** (todos os testes foram com volume 0), botões na mão. Só foi jogado o começo (caverna).

## Correções
| O quê | Onde |
|---|---|
| Unity via 0 núcleos/0 MB e vazava ~6,7 MB/min | `src/procfix.py` (`bionic_file_on_load`), `experiments/2026-12-31-nucleos-zero.md` |
| 47 → 60 imagens/s: o jogo desenha 320x240 e o port dobra (antes desenhava cada pixel 4 vezes) | lançador (`UA_RENDER_SIZE=320x240 UA_RENDER_FILTER=nearest`, só em 640x480), `src/nearest.py` |
| Sprites/céu caros na GPU | `src/shaders/e78d3908958397e3.glsl` |
| 3 bytes em Assembly-CSharp (sem Galaxy, sem teclado fantasma, botões de controle) + `force-gfx-mt=1` | `src/hooks/post_convert.sh` |
| 2.946 → 170 eixos do InputManager; palavra-chave de shader em UTF-8 | `src/pmu-arafell.patch`, `src/pmu-trim-joysticks.py` |
| ASTC só nos mapas de sombra/luz (limite de 2 GiB do APK) | `scripts/package.sh` |

## Telas
| Tela | Estado |
|---|---|
| 640x480 | aparelho (R36S), captura da janela inteira, 31/12 |
| 720x720 | PC (test02): 640x480 ampliado para 720x540 |
| 1024x768 | PC (test02): até a escolha de idioma |
| 1280x720 | PC (test02): título; painel em pé (720x1280) **não testado** no aparelho |

## Descartado
- `UA_PRESENT_THREAD=1` a 640x480: sem ganho (46–48 contra 48). Coleta forçada de lixo não devolvia a memória (não era o heap do Mono).
- Capturas `shot-*` com `UA_RENDER_SIZE` mostravam só um canto: era a captura, lida depois da ampliação (corrigido em `src/nearest.py`).

## Construir
`scripts/build-host.sh` (host próprio em `~/gk/pmu-cpu`) → `UAHOST=~/gk/pmu-cpu/runtime/host/out/ua_host scripts/package.sh`. Teste: `scripts/r36s.sh`.
Teste passando pelo menu: `scripts/device/menu-teste.sh`. No console há cópia antiga em `/roms/arafell-antes` (~2 GB) que pode ser apagada.
