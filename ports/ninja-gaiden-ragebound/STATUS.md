# Ninja Gaiden: Ragebound — Switch no RG43H

- Atualizado em: 16/12/2026 (fase H, tarde)
- Objetivo: rodar a edição Switch (base v0 + update v458752) no RG43H Pro pelo menu Ports, com imagem, som, controle e saves.
  Critério da fase 1: tela de título por captura — atingido (c12). **Primeira fase jogável por captura e injeção — atingido (d9/d11).**
- Backend: NSO original + runtime NextOS NVN→GLES (cópia do `native-pipi` do Pipistrello em `src/ng-nx`, GPL3, créditos
  NextOS/Muse) + tradutor Maxwell→GLSL ES (`src/ng-nx/shader-translator`).
- Dados: `gamedata/` e `build/guest/` (fora do Git, nunca distribuir). Triagem: [experiments/2026-12-15-triagem-switch.md](experiments/2026-12-15-triagem-switch.md).
- Binários do jogo: main `5cbaf9e3…`, sdk `0cc95d4d…`, subsdk0 `9c8b2c03…` (SDK 19.3.15, Unity 2022.3.62f3).
- Aparelho: RG43H Pro, dArkOS, **<ip-do-console>** (confirmado por SSH e modelo em 16/12). Instalação de teste em
  `/roms/ports/ninjagaiden/` (launcher no menu Ports).

## Como reproduzir
1. `scripts/A-guest.sh` (WSL) → `build/guest/` (RomFS 423/423 conferido por SHA-256, contratos). [fase A](experiments/2026-12-16-A-guest.md)
2. `scripts/deploy.sh all` (1.ª vez) → `scripts/cycle.sh <tag> <collect 0|1> <s>` (compila, envia, roda, importa shaders, PNG).
3. Diagnóstico: `scripts/force.sh <tag> <red|tex|texN|ucol|vcol|textint|texw> <hash>`; variáveis `MOMO_UNIFORM_PAIR`,
   `MOMO_FBO_FRAME`+`MOMO_PASS_DUMP`, `MOMO_ATTR_PAIR`, `NG_BIND_FRAME`, `NG_SAMP_DIAG/AFTER`, `NG_NO_BLEND`.

## Último resultado confirmado (d9/d11, binário `409e0685…`, catálogo 51 shaders)
- **Primeira fase por captura**, com HUD (`captures/marcos/2026-12-16-d11-fase1-hud.png`); 420 s sem parar.
  Injeção: direita/esquerda/A/B/X/Y chegam ao HID e o ninja muda de posição. [fase D](experiments/2026-12-16-D-injecao-primeira-fase.md)
- Fase 1 ~15 q/s (com diagnóstico e capturas ligados); menus 20–23. RSS pico 1,77 GB, MemAvailable mín. ~85 MB (zram ativa).
- Exige `BC_MEMORY_BUDGET_MIB=1792` + `NG_ALIAS_GIB=32` (já no `console/port.env`): com alias de 4 GiB o VAMM do Unity
  esgota e devolve NULL ao entrar na fase.
- Título/logo (c12) e correções anteriores: [fase C](experiments/2026-12-16-C-primeiro-quadro.md).
- Inject: "a" = B do Switch, "b" = A do Switch.

## Launcher do menu (fase E, 16/12)
- `Ninja Gaiden Ragebound.sh` instalado: fecha o ES e religa ao sair, Select+Start, 16:9 com faixas. [fase E](experiments/2026-12-16-E-launcher-fps-save.md)
- Fase 1 sem `BC_DIAG`: **13,1–13,5 q/s** (parado; medido ainda esticado em 4:3).
- Save grava e o arquivo é reaberto; **retomar progresso não provado**.

## Fase F (16/12) — texto e desempenho ([detalhe](experiments/2026-12-16-F-texto-e-desempenho.md))
- **Texto resolvido** (captura): swizzle R8 nativo + des-embaralhamento block-linear do atlas. Saves do usuário preservados.
- Fase 1 14,1–14,4 q/s com `MOMO_SUBMIT_FINISH=0` (antes 13, caindo a 10 quente). **usuário ainda vê frameskip.**
- Gargalo em aberto: **primeiro** rodar `scripts/cpusample.sh` na fase (suspeita de CPU saturada, não medida direito);
  depois `T2_GPU_PIPELINE=1` com o erro de reuso de comandos (c9) investigado.
- Fontes alteradas têm cópia `.before-*`; binário anterior em `build/bin/ng-nx.before-t5`.
- Shaders coletados pelo launcher (`reports/shaders/`, `data/`) precisam ser importados à mão (catálogo + `translator.py`).

## Pendências conhecidas
- SSBO/instância (`221472e5`: LDG via `c0[0x110]`, `gl_InstanceID`) — provisório, lê 0. `BindStorageBuffer*`,
  `Draw*Instanced` sem implementação (param com nome se chamados).
- Som: o jogo abre `audout:u` (ALSA 48 kHz) e audren REV15; não ouvido (testes com volume 0). hwopus sem decodificação no log.
- Pacote, giro RG52: não feitos. q/s com 16:9 não remedido.

- Próximo passo: usuário joga pelo menu (imagem, som, controle) e passa um checkpoint para provar o load; depois, texto.
- Validação: local — guest ok / aparelho — 420 s pelo launcher / visual — fase 1 por captura, sem texto (falta usuário ver) / áudio — não ouvido / controle — injeção chega ao jogo / saves — grava e reabre, retomada não provada.

## Fase G (16/12) — gargalo ([detalhe](experiments/2026-12-16-G-gargalo-cpu.md))
- **CPU não satura** (41% total; render 52%, principal 35%): metade do tempo cada uma espera. Teto real = **calor**:
  >75 °C a GPU cai 900→300 MHz e o quadro vai de 45 para ~68 ms.
- `COTM_RESOURCE_LOOKUP_CACHE=1`: replay 30→21 ms de CPU (falta pôr no `port.env`). getenv em cache no binário atual.
- Thread do jogo em giro (~7.500 acordadas/s, ~17% de um núcleo) a identificar.
- `run-test.sh` agora usa 16:9 como o menu (não enviado). RAM: pico 1,8 GB, folga 60–80 MB — no limite.
- Próximo (usuário): clocks fixos abaixo do corte térmico → resolução menor em modo dock → texturas comprimidas.

## Fase H (16/12) — clocks, dock, texturas, thread de giro ([detalhe](experiments/2026-12-16-H-clocks-dock-texturas.md))
- Medido pelo `run-test.sh` 16:9 (enviado, com `NG_CPU_KHZ`/`NG_GPU_HZ` e log de temp/freq), 8 min, início ≤60 °C.
  Cena: diálogo inicial da fase 1 (as rodadas comparam entre si; jogando pode diferir).
- **Clocks:** fábrica 16 q/s (GPU presa em 300 MHz a 81 °C); **CPU 1416 + GPU 700 → 20,3 q/s estáveis, 75 °C**;
  1200/800 → 18,6. Falta levar 1416/700 ao launcher do menu.
- **Dock 960x540** (offsets do NG em `pipi_dock_res.h`): +3%, não adotado.
- **Texturas:** sprites são ASTC nativo; o esquema do Torchlight não se aplica. Volume está em RGBA8 `COMPRESSIBLE`
  (provável RT); não medido.
- **Thread de giro = `Job.Worker 0/1` + `UnityGfxDeviceWorker`** (`boot.config use-sleep-for-yield=25`).
  `NG_SLEEP_MIN_NS=1000000` no `port.env`: q/s igual, −2,7 °C.
- Binário `d502187c…` (anterior `bin/ng-nx.before-h` no console).
