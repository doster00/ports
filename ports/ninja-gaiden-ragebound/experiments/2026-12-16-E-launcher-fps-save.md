# 16/12/2026 — Fase E: launcher do menu, q/s na fase 1, save (RG43H Pro, <ip-do-console>)

Binário `409e0685…`. Launcher `console/Ninja Gaiden Ragebound.sh` em `/roms/ports/`; teste `console/menu-test.sh`
(lança pelo cgroup do ES, injeta, fotografa por kmsgrab, fecha com TERM ou Select+Start).

## Achados do launcher (corrigidos)
- Sem `BC_CAPTURE_FIRST=1` o jogo para no boot com `STOP NVN_PRESENT_BLACK detail=0x78` (120 quadros pretos).
- O processo se chama `terminator2d-ne` (renomeado pelo runtime), não `ng-nx`: exitwatch e testes procuram os dois.
- Apresentação padrão é `stretch` (16:9 esticado em 4:3). `NEXTOSSETTINGS.txt` com `video.aspect=preserve` → 1024x576.
- Fechar o ES, religar ao sair (PORT_EXIT=143) e Select+Start: confirmados.

## Medidas (m6, BC_DIAG=0, só a captura obrigatória do quadro 1 + 1 kmsgrab após a janela)
- Fase 1, ninja parado, 180–420 s: **13,1–13,5 q/s** (`scripts/fps.py`, médias de 60 quadros). Ainda com apresentação esticada;
  não remedido com 16:9. SoC 61 °C no início e 72 °C no fim (outras rodadas até 80 °C).
- `AW_RELEASE=1` (m7, sem coleta, log 2,3x menor): 13,6–13,7 q/s. O log não é o gargalo; coleta fica ligada.
- RSS pico 1,77 GB; MemAvailable mín. 53–95 MB; swap usado até ~950 MB. 420 s sem queda.

## Save
- Saves apagados → sA (avisos de 1.ª execução; grava `ac.bin`, `systems.bin`) → sB (grava `Savegames/savegame_0.bin` e
  `ac_0.bin`, chega à fase 1) → sC reabre, abre `savegame_0.bin` 9x sem erro, hash igual.
- **Retomar progresso NÃO provado**: sC volta à cena de abertura (o save é do começo). Precisa passar um checkpoint.
- Saves do teste em `saves.teste-load/` no aparelho; `saves/` voltou aos de antes.

## Defeito visto (anterior ao launcher)
- **Texto não aparece**: opções do menu, diálogos e legendas vazios; ícones de botão e logo aparecem. A captura d9 (1500)
  já não tinha legenda. Causa não investigada.
