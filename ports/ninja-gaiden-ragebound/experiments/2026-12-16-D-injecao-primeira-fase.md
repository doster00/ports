# 16/12/2026 — Fase D: injeção no título → primeira fase (RG43H Pro, <ip-do-console>)

Binário final `409e0685…` (build-local.py com `T2_SHADERS=1`), catálogo 51 shaders reais (20 vertex + 31 fragment).
Rodadas por `scripts/run.sh`/`scripts/cycle.sh` (volume 0, ES religado ao fim). Injeção por `console/inject.py`.

| Rodada | Mudança (uma por vez) | Resultado |
|---|---|---|
| d1 | injeção "a" | parou no quadro 1: `NVN_RECEIPT_DIRECTORY` errno 0x11 (EEXIST: run_id aleatório repetido) |
| d2 | host aceita EEXIST; RID = horário | título estático 300 s; HID recebe 0x2 (= **B** do Switch) e 0x400 (+) |
| d3 | injeção "b" (BTN_EAST = **A** do Switch) | título avança para diálogo (A/X/B); para em shader novo |
| d4 | +2 shaders | passa; `CPU_FAULT` main+0xb55530: alocação de 32 MiB devolve NULL (laço escreve em 0x0) |
| d5/d6/d7 | `BC_MEMORY_BUDGET_MIB` 2048 / 1792 / 3285 | todos caem **mais cedo** (alocador do Unity, 16 MiB → NULL) |
| d8 | `NG_ALIAS_GIB=32` (alias era 4 GiB) + 1792 | passa do ponto; +10 shaders; para em `ZERO_R8_RENDER_TARGET_CONTRACT` |
| d9 | contrato R8 relaxado (alvo 480x270 em pool 0xa2) | **primeira fase por captura**, 420 s sem parar, ~15 q/s na fase |
| d10 | movimento | 2 shaders novos (para sem coleta) |
| d11 | coleta | HUD aparece; direita/esquerda/B/Y/X chegam ao HID; ninja muda de posição |

## Causas e correções
- **Alias de 4 GiB herdado do T2/Pipistrello**: o VAMM do Unity (SDK 19) reserva espaço proporcional à memória total
  (InfoType 2/3); com 4 GiB não cabe nem o orçamento de 1536 MiB até o fim. Switch real tem alias ≥ 64 GiB.
  `loader.c`: `ALIAS_SIZE = ng_alias_size()` (env `NG_ALIAS_GIB`, 4–48, padrão 4). Usar 32 com orçamento 1792.
- `nvn_present.h`: diretório de recibos existente não é erro.
- `nvn_framebuffers.h`: alvo R8 fora do contrato do Zero só gera `NG_R8_TARGET_RELAXED` (`NG_R8_STRICT=1` restaura).
- Mapa de botões do inject: "a" = BTN_SOUTH = B do Switch; "b" = BTN_EAST = A do Switch.

## Medidas (d9, com BC_DIAG/capturas ligados)
- Título → fase: ~150 s da partida até a fase (inclui ~10 toques de A).
- Fase 1: 15,0 q/s estável (horário das capturas a cada 300 quadros). Menus 20–23 q/s.
- RSS pico 1,77 GB; MemAvailable mínimo 81–93 MB (zram de 1,5 GB ativa).

## Evidência
- `captures/marcos/2026-12-16-d9-fase1.png` (cais sob chuva), `2026-12-16-d11-fase1-hud.png` (com HUD).
- Logs em `runs/d1..d11/`.

## Não medido / pendente
- Som (hwopus só abriu o gerenciador; decodificação não exercitada nos logs), saves, launcher, fps sem diagnóstico.
- SSBO/instância continuam provisórios (lê 0); nenhuma chamada desconhecida apareceu em d9/d11.
