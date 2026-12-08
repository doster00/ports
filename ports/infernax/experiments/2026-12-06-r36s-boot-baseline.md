# Infernax no R36S: boot, linha de base e render scale 0,5 (06/12/2026)

- Aparelho: R36S `dArkOSen-r36` <IP do console>, 895 MB RAM + 511 MB swap em partição (zram/partição do sistema, não arquivo), tela DSI 640x480, libmali do sistema.
- Host: `infernax-nvn` SHA-256 `68a9c55b…ae00b` (Build ID a89c3d5e), copiado para `~/infx/` (exFAT sem +x). Dados em `/roms/ports/infernax` (cópia do usuário; `Infernax.sh` também copiado). Bundle ativo URP 0,75 `e69a944c…0d37`.
- Runner: `scripts/r36s-run.sh <rótulo> <s>` (para o ES, bind mount opcional `DATA=`, save vazio por rodada, `DM_FRONT_SHOT` a cada 30 s, RSS/swap/temp/GPU a cada 5 s, religa ES e Playback 30%). Coleta: `scripts/pull.sh`, conversão `scripts/bgra2png.py`.
- GPU: governor simple_ondemand, **max_freq do sistema é 520 MHz** (não 400 como no AW); disponíveis 400/480/520/600. Cai a 400 MHz com ~80 °C.
- Entradas: `DM_KEYS` por quadro (A ×4 até "Register your name", Down×4, Right, A em DONE, A…). Teclas disparam por número de quadro, então cenas divergem entre configurações de velocidade diferente.

## Resultados (frame time p50 por janela de 300 quadros, ms)
| rodada | bundle | cena alcançada | p50 por janela | RSS máx | swap máx | temp máx |
|---|---|---|---|---|---|---|
| base1 (150 s) | 0,75 | menus até nome | 57,9 66,4 64,9 58,7 62,7 66,7 62,6 | 794 MB | 374 MB | 75,4 °C |
| base2 (200 s) | 0,75 | idem (Plus não confirma nome) | 54,0 50,6 66,7 57,5 62,3 65,0 63,2 63,1 66,7 | 780 MB | 377 MB | 77,7 °C |
| base3 (200 s) | 0,75 | **cutscene de abertura (livro)** | 58,7 63,9 57,4 58,8 62,3 66,7 63,7 66,7 | 794 MB | 485 MB | 80,8 °C |
| urp050 (200 s) | 0,5 `e7a68595…c17c` | só até nome (Down chegou cedo) | 55,8 50,1 66,7 50,2 51,9 54,1 54,4 54,6 54,4 54,2 | 789 MB | 428 MB | 80,8 °C |

- ~15–16 q/s com 0,75 (p50 ~63 ms, quantizado perto de 66,7 = 4 vsyncs); 0,5 deu p50 ~54 ms nas janelas de menu (~−14%), **mas cena diferente da base3** → não é A/B válido. GPU ms não disponível (libmali sem timestamps).
- Memória: cabe, mas no limite: RSS ~600–790 MB e **swap até 485 de 511 MB** na base3. Sem OOM em 4 rodadas.
- Log: `[RED] no shaderDrawParameters` (não impediu imagem) e `movie: … AAC decoder … outputting silence` (vídeos sem som).
- Imagem: capturas do front em `captures/r36s-20261206/{base1,base2,base3,urp050}/shot-*.png` mostram menus, tela de nome e a cutscene corretas, 16:9 esticado para 640x480 (sem faixas). **Imagem capturada; não confirmada pelo usuário.** Gameplay não alcançado.

## Não feito (orçamento)
- render scale 0,35 (bundle pronto: `build/performance/urp-035/data.unity3d` `7d8e54b4…`; também em `~/infx/data-035.unity3d`), alvo final menor, GPU 600 MHz, malisx2/perfil por passe, ABBA.

## Estado do console ao fim
ES ativo, Playback 30%, GPU max 520 MHz (inalterado), sem bind mount, bundle ativo 0,75 conferido por hash, jogo fechado. `~/infx` com host, variantes 0,5/0,35 e `results/`.
